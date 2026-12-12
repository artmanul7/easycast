// SPDX-License-Identifier: GPL-2.0-or-later
// Auxiliary DSI scanout. Owned exclusively by the presenter, including when
// the game uses the async present thread. No GPU work for the second output.
#pragma once
#include <memory>
#include <array>
#include <chrono>
#include <cerrno>
#include <cstring>
#include <cstdio>
class DuoDrm {
    struct Frame {
        uint32_t handle=0, fb=0, pitch=0;
        size_t bytes=0;
        void *pixels=MAP_FAILED;
    };
    int fd=-1, game=0, oldLight=-1;
    uint32_t conn=0, pipe=0;
    using Clock=std::chrono::steady_clock;
    void *lib=nullptr;
    uint32_t mainCrtc=0;
    unsigned probes=0, busyRetries=0;
    Clock::time_point nextProbe{}, nextModeset{};
    drmModeCrtc saved{};
    drmModeModeInfo mode{};
    std::array<Frame,2> frames{};
    std::unique_ptr<unsigned[]> image;
    unsigned serial=0;
    int front=-1;
    bool available=false, failed=false, dark=false, modified=false;
    const char *path=nullptr;
    decltype(&drmModeSetCrtc) set=nullptr;
    decltype(&drmModeGetCrtc) getCrtc=nullptr;
    decltype(&drmModeFreeCrtc) freeCrtc=nullptr;
    decltype(&drmModeAddFB2) add=nullptr;
    decltype(&drmModeRmFB) removeFb=nullptr;
    decltype(&drmModePageFlip) flip=nullptr;
    void light(int value) {
        if (oldLight<0) return;
        int f=open(path,O_WRONLY|O_CLOEXEC);
        const char c=char('0'+value);
        if (f<0 || ::write(f,&c,1)!=1)
            fprintf(stderr,"EASYCAST_DUO backlight %s value=%d error=%d\n",path,value,errno);
        if (f>=0) ::close(f);
    }
    void off() {
        // Do not touch the main CRTC. If the second output is already
        // inactive at startup there is nothing to detach.
        light(4);
        bool stopped=true;
        if (front>=0 || saved.mode_valid) {
            stopped=set(fd,pipe,0,0,0,nullptr,0,nullptr)==0;
            if (stopped) modified=true;
        }
        auto *current=getCrtc(fd,pipe);
        const bool disabled=current && !current->mode_valid && !current->buffer_id;
        if (current) freeCrtc(current);
        fprintf(stderr,"EASYCAST_DUO off DSI-%d crtc=%u request=%d inactive=%d\n",
                3-game,pipe,int(stopped),int(disabled));
        dark=true;
        serial=0;
        front=-1;
        duo::drmPanel(game,false);
    }
    bool allocate() {
        image.reset(new (std::nothrow) unsigned[640*480]);
        if (!image) return false;
        for(auto &b:frames) {
            drm_mode_create_dumb req{};
            req.width=mode.hdisplay; req.height=mode.vdisplay; req.bpp=32;
            if (ioctl(fd,DRM_IOCTL_MODE_CREATE_DUMB,&req)) return false;
            b.handle=req.handle; b.pitch=req.pitch; b.bytes=req.size;
            if (b.pitch<req.width*4 || b.bytes<size_t(b.pitch)*req.height) return false;
            uint32_t ids[4]{b.handle},pitch[4]{b.pitch},offset[4]{};
            if (add(fd,req.width,req.height,DRM_FORMAT_XRGB8888,ids,pitch,offset,&b.fb,0)) return false;
            drm_mode_map_dumb map{}; map.handle=b.handle;
            if (ioctl(fd,DRM_IOCTL_MODE_MAP_DUMB,&map)) return false;
            b.pixels=mmap(nullptr,b.bytes,PROT_READ|PROT_WRITE,MAP_SHARED,fd,map.offset);
            if (b.pixels==MAP_FAILED) return false;
        }
        return true;
    }
    void paint(Frame &b,duo::PanelFrame layout) {
        const unsigned width=mode.hdisplay,height=mode.vdisplay;
        // The dashboard and keyboard use 640x480 logical touch coordinates.
        // On Plus the LCD always uses integer pitches, independent of the UI scale.
        const bool solo=layout==duo::PanelFrame::VmuOnly;
        for(unsigned y=0;y<height;y++) {
            auto *dst=reinterpret_cast<unsigned*>(static_cast<unsigned char*>(b.pixels)+y*b.pitch);
            if(width==640){
                std::memcpy(dst,image.get()+y*640,640*4);
                continue;
            }
            if(solo){
                std::fill_n(dst,1024,image[0]);
                if(y>=48&&y<720){
                    auto *row=image.get()+(32+(y-48)*13/21)*640+8;
                    for(unsigned x=0;x<1008;x++)dst[x+8]=row[x*13/21];
                }
                continue;
            }
            auto *row=image.get()+((y*5+2)/8)*640;
            for(unsigned x=0;x<1024;x++)dst[x]=row[(x*5+2)/8];
            if(layout==duo::PanelFrame::Keyboard||y<207||y>=549)continue;
            std::fill_n(dst+261,502,image[132*640+168]);
            if(y>=215&&y<541)std::fill_n(dst+269,486,image[137*640+173]);
            if(y>=218&&y<538){
                auto *lcd=image.get()+(140+(y-218)*6/10)*640+176;
                for(unsigned x=0;x<480;x++)dst[272+x]=lcd[x*6/10];
            }
        }
    }
    // Called only until the first usable, independent route is found.
    // The launcher can release KMS objects between DRM master and the first game frame.
    void probe() {
        ++probes;
        conn=pipe=0;
        mode={};saved={};
        auto skip=[&](const char *why){
            fprintf(stderr,"EASYCAST_DUO skip DSI-%d main=%u connector=%u crtc=%u reason=%s\n",
                    3-game,mainCrtc,conn,pipe,why);
        };
        if (!mainCrtc || (game!=1 && game!=2)) {skip("bad-main");failed=true;return;}
        auto getRes=reinterpret_cast<decltype(&drmModeGetResources)>(dlsym(lib,"drmModeGetResources"));
        auto freeRes=reinterpret_cast<decltype(&drmModeFreeResources)>(dlsym(lib,"drmModeFreeResources"));
        auto getCon=reinterpret_cast<decltype(&drmModeGetConnector)>(dlsym(lib,"drmModeGetConnector"));
        auto freeCon=reinterpret_cast<decltype(&drmModeFreeConnector)>(dlsym(lib,"drmModeFreeConnector"));
        auto getEnc=reinterpret_cast<decltype(&drmModeGetEncoder)>(dlsym(lib,"drmModeGetEncoder"));
        auto freeEnc=reinterpret_cast<decltype(&drmModeFreeEncoder)>(dlsym(lib,"drmModeFreeEncoder"));
        getCrtc=reinterpret_cast<decltype(getCrtc)>(dlsym(lib,"drmModeGetCrtc"));
        freeCrtc=reinterpret_cast<decltype(freeCrtc)>(dlsym(lib,"drmModeFreeCrtc"));
        add=reinterpret_cast<decltype(add)>(dlsym(lib,"drmModeAddFB2"));
        removeFb=reinterpret_cast<decltype(removeFb)>(dlsym(lib,"drmModeRmFB"));
        set=reinterpret_cast<decltype(set)>(dlsym(lib,"drmModeSetCrtc"));
        flip=reinterpret_cast<decltype(flip)>(dlsym(lib,"drmModePageFlip"));
        if (!getRes||!freeRes||!getCon||!freeCon||!getEnc||!freeEnc||!getCrtc||!freeCrtc||!add||!removeFb||!set||!flip) {skip("symbols");failed=true;return;}
        auto *res=getRes(fd);
        if (!res) {skip("resources");return;}
        uint32_t used=0, possible=0, active=0;
        bool incomplete=false;
        for (int i=0;i<res->count_connectors;i++) {
            auto *c=getCon(fd,res->connectors[i]);
            if (!c) {incomplete=true;continue;}
            const bool target=c->connector_type==DRM_MODE_CONNECTOR_DSI &&
                c->connector_type_id==unsigned(3-game) && c->connection==DRM_MODE_CONNECTED && c->count_modes>0;
            if(target){
                conn=c->connector_id;
                mode=c->modes[0];
                for(int m=0;m<c->count_modes;m++) if(c->modes[m].type&DRM_MODE_TYPE_PREFERRED){mode=c->modes[m];break;}
            }
            for(int j=-1;j<(target?c->count_encoders:0);j++){
                uint32_t eid=j<0?c->encoder_id:c->encoders[j];
                auto *enc=eid?getEnc(fd,eid):nullptr;
                if(!enc){
                    if(j<0 && eid)incomplete=true;
                    continue;
                }
                if(target){
                    if (j<0) active=enc->crtc_id;
                    possible|=enc->possible_crtcs;
                } else if(enc->crtc_id) {
                    for(int k=0;k<res->count_crtcs&&k<32;k++)
                        if (enc->crtc_id==res->crtcs[k]) used|=1u<<k;
                }
                freeEnc(enc);
            }
            freeCon(c);
        }
        for(int k=0;k<res->count_crtcs && k<32;k++){
            const uint32_t id=res->crtcs[k];
            if (id!=mainCrtc && (!active||active==id) && (possible&~used&(1u<<k))){pipe=id;break;}
        }
        freeRes(res);
        fprintf(stderr,"EASYCAST_DUO probe DSI-%d main=%u active=%u possible=0x%x used=0x%x mode=%ux%u attempt=%u\n",
                3-game,mainCrtc,active,possible,used,mode.hdisplay,mode.vdisplay,probes);
        if(incomplete){skip("incomplete-routing");return;}
        if(!conn){skip("connector");return;}
        if(!pipe){skip("independent-crtc");return;}
        if(!((mode.hdisplay==640&&mode.vdisplay==480)||(mode.hdisplay==1024&&mode.vdisplay==768))){skip("mode");return;}
        auto *old=getCrtc(fd,pipe);
        if(!old) {skip("read-crtc");return;}
        saved=*old;freeCrtc(old);
        fprintf(stderr,"EASYCAST_DUO previous crtc=%u mode_valid=%d buffer_id=%u\n",pipe,saved.mode_valid,saved.buffer_id);
        if(saved.mode_valid && !active){skip("unassigned-active-mode");return;}
        // An independent DSI already bound to this CRTC may have no primary FB.
        // Match the game presenter: no previous primary FB means disable on exit.
        if(saved.mode_valid && !saved.buffer_id)
            fprintf(stderr,"EASYCAST_DUO DSI-%d attached without previous framebuffer\n",3-game);
        path=game==1?"/sys/class/backlight/backlight1/bl_power":"/sys/class/backlight/backlight0/bl_power";
        int f=open(path,O_RDONLY|O_CLOEXEC);
        char c;
        if(f>=0) {
            if(::read(f,&c,1)==1&&c>='0'&&c<='4') oldLight=c-'0';
            ::close(f);
        }
        available=true;
        fprintf(stderr,"EASYCAST_DUO target=DSI-%d crtc=%u %ux%u bl_power=%d\n",3-game,pipe,mode.hdisplay,mode.vdisplay,oldLight);
    }
public:
    bool pending=false;
    void init(int card,void *library,int gameDsi,uint32_t gameCrtc) {
        fd=card;lib=library;game=gameDsi;mainCrtc=gameCrtc;
        duo::drmPanel(game,false);
        probe();
    }
    void present() {
        if(pending)return;
        if(!available){
            // Retry immediately after the game modeset, then at bounded intervals.
            // No sleeps and no per-frame probing on single-screen devices.
            static constexpr unsigned delaysMs[]={100,300,800};
            if(failed || probes>=5 || Clock::now()<nextProbe)return;
            probe();
            if(!available){
                if(probes<5)nextProbe=Clock::now()+std::chrono::milliseconds(delaysMs[probes-2]);
                else fprintf(stderr,"EASYCAST_DUO no safe secondary output after %u attempts\n",probes);
                return;
            }
        }
        if(!duo::enabled()){
            if(!dark) off();
            return;
        }
        if(failed || (busyRetries && Clock::now()<nextModeset))return;
        if(!image && !allocate()){
            failed=true;
            fprintf(stderr,"EASYCAST_DUO allocation failed\n");
            return;
        }
        duo::PanelFrame layout;
        if(!duo::readPanel(image.get(),serial,layout)) return;
        int index=front==0?1:0;
        auto &b=frames[index];
        paint(b,layout);
        if(front<0) {
            if(set(fd,pipe,b.fb,0,0,&conn,1,&mode)) {
                const int error=errno;
                if((error==EBUSY || error==EAGAIN || error==EINTR) && busyRetries<3){
                    ++busyRetries;
                    nextModeset=Clock::now()+std::chrono::milliseconds(80*busyRetries);
                    serial=0; // Re-submit even if the dashboard content did not change.
                    fprintf(stderr,"EASYCAST_DUO retry DSI-%d modeset errno=%d attempt=%u\n",3-game,error,busyRetries);
                    return;
                }
                failed=true;
                fprintf(stderr,"EASYCAST_DUO modeset failed errno=%d\n",error);
                return;
            }
            busyRetries=0;
            modified=true;
            light(0);
            dark=false;
            duo::drmPanel(game,true);
            fprintf(stderr,"EASYCAST_DUO ready DSI-%d crtc=%u fb=%u\n",3-game,pipe,b.fb);
        } else {
            if (flip(fd,pipe,b.fb,DRM_MODE_PAGE_FLIP_EVENT,&pending)) {
                if(errno==EBUSY){serial=0;return;}
                fprintf(stderr,"EASYCAST_DUO flip failed errno=%d\n",errno);
                failed=true;off();return;
            }
            pending=true;
        }
        front=index;
    }
    void restore() {
        duo::drmPanel(0,false);
        if(!available) return;
        if(modified) {
            int r=(saved.mode_valid&&saved.buffer_id)?set(fd,pipe,saved.buffer_id,saved.x,saved.y,&conn,1,&saved.mode)
                                 :set(fd,pipe,0,0,0,nullptr,0,nullptr);
            if (r) fprintf(stderr,"EASYCAST_DUO restore failed errno=%d\n",errno);
        }
        if(oldLight>=0&&(modified||dark)) light(oldLight);
        for(auto &b:frames){
            if (b.pixels!=MAP_FAILED) munmap(b.pixels,b.bytes);
            if (b.fb) removeFb(fd,b.fb);
            if (b.handle) {
                drm_mode_destroy_dumb d{}; d.handle=b.handle;
                ioctl(fd,DRM_IOCTL_MODE_DESTROY_DUMB,&d);
            }
        }
        available=false;
    }
};
