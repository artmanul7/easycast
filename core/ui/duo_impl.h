// SPDX-License-Identifier: GPL-2.0-or-later
// Included once by gui.cpp. All emulator commands run on its rendering thread.
#include "duo.h"
#include "duo_menu.h"
#include "easycast_bright.h"
#include "duo_palette.h"
#include "hw/pvr/easycast_fast.h"
#include <deque>
#include <ctime>
#include <condition_variable>
#include <cmath>
namespace duo {
#include "duo_art.h"
static std::condition_variable changed;
static std::atomic<bool> attached{false};
static std::atomic<bool> dirty{true};
#if defined(__linux__) && !defined(__ANDROID__)
static std::atomic<int> activeDsi{0};
static PanelFrame publishedLayout=PanelFrame::Dashboard;
static bool restart=false;
bool restartRequested(){return restart;}
static int panelBrightnessPercent(int percent, bool inherit);
static int systemPanelLevel();
static void screenPicker(int current){
 static int wanted=0;
 constexpr const char *title="Restart EasyCast?";
 int screen=current;
 if(ImGui::Combo("Game screen (restart)",&screen,"Top\0Bottom\0") && screen!=current){
  wanted=screen;
  ImGui::OpenPopup(title);
 }
 auto size=ImGui::GetIO().DisplaySize;
 ImGui::SetNextWindowPos({size.x*.5f,size.y*.5f},ImGuiCond_Appearing,{.5f,.5f});
 ImGui::SetNextWindowSize({std::min(size.x*.94f,uiScaled(480.f)),0});
 bool open=true;
 if(ImGui::BeginPopupModal(title,&open,ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoMove)){
  ImGui::TextWrapped("Restart to use the %s screen for games.",wanted?"bottom":"top");
  if(game_started)ImGui::TextWrapped("The game will close. Unsaved progress will be lost.");
  if(ImGui::Button("Cancel",ScaledVec2(115,0))||ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight,false)||ImGui::IsKeyPressed(ImGuiKey_Escape,false))
   ImGui::CloseCurrentPopup();
  ImGui::SetItemDefaultFocus();
  ImGui::SameLine();
  if(ImGui::Button("Restart",ScaledVec2(115,0))){
   config::EasycastScreen=wanted;
   SaveSettings();
   ImGui::CloseCurrentPopup();
   restart=true;
   dc_exit();
  }
  ImGui::EndPopup();
 }
}
int gameConnector(){return activeDsi.load();}
void drmPanel(int gameDsi, bool available){
 activeDsi=gameDsi;
 attached=available;
 dirty=true;
}
#endif
#ifdef _WIN32
static config::Option<int,false> brightness("easycast.DuoBrightness",100);
#elif defined(__linux__) && !defined(__ANDROID__)
static config::Option<int,false> brightness("easycast.DuoBrightness",0);
#else
static config::Option<int,false> brightness("easycast.DuoBrightness",55);
#endif
// Old profiles have only DuoBrightness. Keep that level for both zones until edited.
static config::Option<int,false> panelBrightness("easycast.DuoPanelBrightness",0);
static config::Option<bool,false> on("easycast.Duo",true);
static config::Option<bool,false> vmuOnly("easycast.DuoVmuOnly",false);
static config::Option<bool,false> fastToggle("easycast.DuoFastToggle",true);
static config::Option<int,false> style("easycast.DuoTheme",0);
static std::atomic<bool> active{false};
std::atomic<bool> muted{false};
static config::Option<bool,false> menuSwap("easycast.NintendoMenu",false);
bool nintendo(){return menuSwap.get();}
void menuControls(){
 bool swap=nintendo();
 if(ImGui::Checkbox("Nintendo-style menu buttons",&swap))menuSwap=swap;
 ImGui::TextWrapped("Menu only: %s confirms, %s goes back. Game controls stay unchanged.",
     swap?"Dreamcast B":"Dreamcast A",swap?"A":"B");
}
void gameDim(){
#ifdef _WIN32
 int level=config::EasycastBrightness.get();
 if(level>0&&level<100)
  ImGui::GetForegroundDrawList()->AddRectFilled({0,0},ImGui::GetIO().DisplaySize,IM_COL32(0,0,0,(100-level)*255/100));
#endif
}
// Low byte is percentage plus one (zero means no battery), high byte is power state.
static std::atomic<int> power{0};
void battery(int percent,int status){
 const int reading=(std::clamp(percent,-1,100)+1)|(status<<8);
 if(power.exchange(reading)!=reading)dirty=true;
}
bool enabled(){return active;}
bool showing(){
#ifdef _WIN32
 return enabled();
#else
 return enabled()&&attached;
#endif
}
#if defined(__linux__) && !defined(__ANDROID__)
// Test 1/2 saved 55/0 even when neither slider had ever been used.
// An edited VMU always materialized the panel value in those builds.
static bool systemVmu(){
 return brightness.get()==0 || (brightness.get()==55 && panelBrightness.get()==0);
}
static bool systemPanel(){
 return panelBrightness.get()<0 || (panelBrightness.get()==0 && systemVmu());
}
static int vmuLevel(){
 return systemVmu()?systemPanelLevel():std::clamp(brightness.get(),5,100);
}
#else
static int vmuLevel(){return std::clamp(brightness.get(),5,100);}
#endif
static int panelLevel(){
#if defined(__linux__) && !defined(__ANDROID__)
 if(systemPanel())return systemPanelLevel();
#endif
 return panelBrightness.get()==0?vmuLevel():std::clamp(panelBrightness.get(),5,100);
}
static int backlight(){
#ifdef __ANDROID__
 // Both regions share one physical backlight. Only the dimmer region needs tinting.
 return vmuOnly.get()?vmuLevel():std::max(vmuLevel(),panelLevel());
#elif defined(__linux__)
 return panelBrightnessPercent(vmuOnly.get()?vmuLevel():std::max(vmuLevel(),panelLevel()),
     systemVmu() && (vmuOnly.get() || systemPanel()));
#else
 return 100;
#endif
}
static unsigned shade(unsigned rgb,int level,int maximum){
 if(level==maximum)return rgb;
 return (((rgb>>16&255)*level/maximum)<<16)
       |(((rgb>>8&255)*level/maximum)<<8)
       |((rgb&255)*level/maximum);
}
void settingsTab(){
 int screen=config::EasycastScreen.get()==1?1:0;
 const bool drm=std::getenv("EASYCAST_DRM_PRESENT")!=nullptr;
#if defined(__linux__) && !defined(__ANDROID__)
 if(drm)screenPicker(screen);
 else
#endif
 if(ImGui::Combo("Game screen",&screen,"Top\0Bottom\0"))
  config::EasycastScreen=screen;
 int level=config::EasycastBrightness.get();
 bool automatic=level<=0;
 if(ImGui::Checkbox("Use system game brightness",&automatic)){
  level=automatic?0:70;
  config::EasycastBrightness=level;
 }
 ImGui::BeginDisabled(automatic);
 int gameLevel=automatic?100:std::clamp(level,5,100);
 if(ImGui::SliderInt("Game brightness",&gameLevel,5,100,"%d%%",ImGuiSliderFlags_AlwaysClamp)){
  if(drm)easycast_bright::set(gameLevel);
  else config::EasycastBrightness=gameLevel;
 }
 ImGui::EndDisabled();
 ImGui::Separator();
 bool v=on;
 if(ImGui::Checkbox("Second screen",&v))on=v;
 int b=vmuLevel(),panel=panelLevel();
 ImGui::BeginDisabled(!v);
 int layout=vmuOnly.get()?1:0;
 if(ImGui::Combo("Display mode",&layout,"Dashboard\0VMU only\0"))vmuOnly=layout==1;
#if defined(__linux__) && !defined(__ANDROID__)
 // Keep the existing sliders. One step below 5% returns that zone to BananaOS.
 if(drm){
  b=systemVmu()?4:b;
  panel=systemPanel()?4:panel;
  if(ImGui::SliderInt("VMU brightness",&b,4,100,b==4?"System":"%d%%",ImGuiSliderFlags_AlwaysClamp)){
   if(!panelBrightness.get())panelBrightness=panel==4?-1:panel;
   brightness=b==4?0:b;
  }
  if(!layout&&ImGui::SliderInt("Panel brightness",&panel,4,100,panel==4?"System":"%d%%",ImGuiSliderFlags_AlwaysClamp)){
   if(systemVmu())brightness=0;
   panelBrightness=panel==4?-1:panel;
  }
 }else
#endif
 {
 if(ImGui::SliderInt("VMU brightness",&b,5,100,"%d%%",ImGuiSliderFlags_AlwaysClamp)){
  if(!panelBrightness.get())panelBrightness=panel;
  brightness=b;
 }
 if(!layout&&ImGui::SliderInt("Panel brightness",&panel,5,100,"%d%%",ImGuiSliderFlags_AlwaysClamp))
  panelBrightness=panel;
 }
 if(!layout){
  int mode=fastToggle.get()?1:0;
  if(ImGui::Combo("Fast Fwd",&mode,"Hold\0Toggle\0"))fastToggle=mode==1;
 }
 ImGui::EndDisabled();
 if(layout==1){
  ImGui::TextWrapped("The VMU fills the second screen. Touch controls are off.");
  return;
 }
 int n=style;
 if(ImGui::Combo("Theme",&n,"System (Auto)\0Classic Dark\0Classic Light\0"))style=n;
 ImGui::TextWrapped("Panel brightness adjusts everything around the VMU. System follows BananaOS at startup.");
 ImGui::TextWrapped(fastToggle.get()?"Tap Fast Fwd to speed up. Tap again to stop.":"Hold Fast Fwd to speed up. Release to stop.");
 ImGui::TextWrapped("Use the arrows below the LCD to select a VMU. Tap twice to load or overwrite a state.");
}
using Frame=std::array<unsigned,640*480>;
static Frame background,display,canvas;
static std::atomic<bool> lcdChanged{false};
static std::mutex video,input,lcdLock;
static unsigned version;
static unsigned char screens[8][1536];
static unsigned valid=0;

static int selected=0;
static std::deque<int> commands;
static bool buttonsEnabled=false; // Protected by input, including Android touch events.
static int held=-1;
// Only stop acceleration started by Duo. A controller can also change the core flag.
static bool duoFast=false;
static bool canAccelerate(){
 return game_started&&gui_state==GuiState::Closed&&!settings.network.online
     &&!settings.naomi.multiboard&&!settings.raHardcoreMode;
}
static void stopFast(){
#if defined(__linux__) && !defined(__ANDROID__) && !defined(LIBRETRO)
 easycast_fast::enabled.store(false,std::memory_order_relaxed);
#endif
 if(duoFast)settings.input.fastForwardMode=false;
 duoFast=false;
}
static void updateFast(bool heldDown,bool tapped){
 bool& fast=settings.input.fastForwardMode;
 if(!fast)duoFast=false;
 if(!canAccelerate())stopFast();
 else if(fastToggle.get()){
  if(tapped)duoFast=fast=!fast;
 }else if(!heldDown)stopFast();
 else if(!fast)duoFast=fast=true;
#if defined(__linux__) && !defined(__ANDROID__) && !defined(LIBRETRO)
 easycast_fast::enabled.store(duoFast && fast && gameConnector()!=0,std::memory_order_relaxed);
#endif
}
static int confirm=-1,confirmSlot=-1;
static u64 until;
static std::string notice;
enum class Stage { Idle, Queued, Writing };
static Stage stage=Stage::Idle;
static std::atomic<SaveResult> saved{SaveResult::Failed};
static int operation=-1, targetSlot=-1;
static bool stateBusy=false; // input mutex, including Android events
static u64 ignoreStateUntil=0;
static std::string stateText;
static u64 stateDeadline=0;
static bool stateError=false;

void drawStateStatus(){
 if(stateText.empty() || (stage==Stage::Idle && getTimeMs()>=stateDeadline))return;
 auto dl=ImGui::GetForegroundDrawList();
 float scale=std::clamp(ImGui::GetIO().DisplaySize.y/480.f,.8f,3.0f);
 float fs=18.f*scale;
 auto font=ImGui::GetFont();
 ImVec2 text=font->CalcTextSizeA(fs,FLT_MAX,0,stateText.c_str());
 float x=std::round((ImGui::GetIO().DisplaySize.x-text.x)/2), y=std::round(ImGui::GetIO().DisplaySize.y-text.y-22.f*scale)-insetBottom;
 ImVec2 a(x-16*scale,y-8*scale),b(x+text.x+16*scale,y+text.y+8*scale);
 dl->AddRectFilled(a,b,IM_COL32(23,22,29,245),10*scale);
 dl->AddRect(a,b,stateError?IM_COL32(255,104,96,255):IM_COL32(245,184,40,255),10*scale,0,1.5f*scale);
 dl->AddText(font,fs,ImVec2(x,y),IM_COL32(255,252,246,255),stateText.c_str());
}
void reset(){
 std::lock_guard<std::mutex> l(lcdLock);
 valid=0;dirty=true;
}
void publish(int id,const unsigned char* data){
 if(id<0||id>=8)return;
 std::lock_guard<std::mutex> l(lcdLock);
 if(!(valid&(1u<<id))||memcmp(screens[id],data,1536)){
  memcpy(screens[id],data,1536);valid|=1u<<id;lcdChanged=true;
 }
}
#if defined(__linux__) && !defined(__ANDROID__)
bool readPanel(unsigned *out,unsigned &serial,PanelFrame &kind){
 std::lock_guard<std::mutex> l(video);
 if(version==serial)return false;
 memcpy(out,display.data(),sizeof(display));serial=version;kind=publishedLayout;return true;
}
#endif
bool read(unsigned* out,unsigned &serial){
 std::lock_guard<std::mutex> l(video);
 if(version==serial)return false;
 memcpy(out,display.data(),sizeof(display));serial=version;return true;
}
namespace keys {
 extern bool open,panel;
 extern std::atomic<int> tapped;
 int at(int x,int y);
}
static int hit(int x,int y){
 if(x<12||x>=628)return -1;
 if(y>=401&&y<466)return x<314?6:x>=326?7:-1;
 if(y<86||y>=388)return -1;
 if(x>=164&&x<476&&y>=333)return x<320?8:9;
 int i=(y-86)/104;
 if((y-86)%104>=94)return -1;
 if(x<152)return i;
 if(x>=488)return i==1&&x>=558?10:i+3;
 return -1;
}
void touch(int x,int y,bool down){
 std::lock_guard<std::mutex> l(input);
 if(keys::panel){
  int k=keys::at(x,y);
  if(down)held=k;
  else{
   if(k>=0&&held==k)keys::tapped=k;
   held=-1;
  }
  return;
 }
 if(!buttonsEnabled)return;
 int h=hit(x,y);
 if((h==3||h==5) && (stateBusy||getTimeMs()<ignoreStateUntil))h=-1;
 if(down){held=h;}
 else{
  if(h==held&&h>=0&&commands.size()<16)commands.push_back(h);
  held=-1;
 }
 dirty=true;
}
static Palette p;
static unsigned pressedInk;
static void box(int x,int y,int w,int h,unsigned c){
 if(x<0||y<0||x+w>640||y+h>480)return;
 for(int j=y;j<y+h;j++)std::fill_n(canvas.data()+j*640+x,w,c|0xff000000);
}
static void label(int x,int y,std::string s,int scale,unsigned c){
 const char* chars="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 :.%/-";
 if(s.empty())return;
 y-=scale/2;
 x-=int((s.size()*6-1)*scale/2);
 for(unsigned char a:s){
  auto g=strchr(chars,toupper(a));
  if(g&&*g)for(int i=0;i<5;i++)for(int j=0;j<7;j++)
   if(glyphs[g-chars][i]&(1<<j))box(x+i*scale,y+(j-3)*scale,scale,scale,c);
  x+=6*scale;
 }
}
static void feedback(std::string s,u64 now,int id=-1){
 notice=s;until=now+2400;confirm=id;dirty=true;
}
static void action(int id,u64 now){
 dirty=true;
 if(id==8||id==9){
  std::lock_guard<std::mutex> l(lcdLock);
  if(valid)do{selected=(selected+(id==8?7:1))%8;}while(!(valid&(1<<selected)));
  return;
 }
 if(!game_started){feedback("NO GAME",now);return;}
 bool again=id==confirm&&now<until&&confirmSlot==config::SavestateSlot.get();
 stateText.clear();confirm=-1;notice.clear();
 if(id==6){gui_open_settings();return;}
 if(id==2){muted=!muted;return;}
 if(id==0&&(gui_state==GuiState::Closed||gui_state==GuiState::Pause)){gui_togglePause();return;}
 if(id==4||id==10){gui_cycleSaveStateSlot(id==4?-1:1);return;}
 if(gui_state!=GuiState::Closed){feedback("RESUME FIRST",now);return;}
 if(id==7){gui_takeScreenshot();return;}
 if(id!=3&&id!=5)return;
 if(!dc_savestateAllowed()||(id==5&&settings.raHardcoreMode)){feedback("UNAVAILABLE",now);return;}
 bool used=dc_getStateCreationDate(config::SavestateSlot)!=0;
 if(id==5&&!used){feedback("EMPTY SLOT",now);return;}
 if(used&&!again){
  confirmSlot=config::SavestateSlot.get();
  feedback(std::string(id==3?"REPLACE SLOT ":"LOAD SLOT ")+std::to_string(confirmSlot+1),now,id);
  stateText=std::string(id==3?"Tap Save again to overwrite slot ":"Tap Load again for slot ")+std::to_string(config::SavestateSlot.get()+1);
  stateError=false;stateDeadline=until;
  return;
 }
 // Publish both panels before stopping the emulator on the following frame.
 operation=id;targetSlot=config::SavestateSlot;
 stage=Stage::Queued;
 {
  std::lock_guard<std::mutex> l(input);
  stateBusy=true;held=-1;commands.clear();
 }
 stateError=false;
 stateText=std::string(id==3?"Saving slot ":"Loading slot ")+std::to_string(targetSlot+1)+"...";
 feedback(id==3?"SAVING...":"LOADING...",now);
}
static void finishState(bool ok){
 const u64 now=getTimeMs();
 stage=Stage::Idle;
 const bool save=operation==3;
 stateError=!ok;
 auto slot=std::to_string(targetSlot+1);
 stateText=ok?"Slot "+slot+(save?" saved":" loaded"):std::string(save?"Save":"Load")+" failed - slot "+slot;
 stateDeadline=now+(ok?1600:3000);
 feedback(ok?"SLOT "+slot+(save?" SAVED":" LOADED"):(save?"SAVE FAILED":"LOAD FAILED"),now);
 until=stateDeadline;
 std::lock_guard<std::mutex> l(input);
 stateBusy=false;ignoreStateUntil=now+320;
}
static void advanceState(){
 if(stage==Stage::Queued){
  if(!game_started || gui_state!=GuiState::Closed || config::SavestateSlot.get()!=targetSlot
     || !dc_savestateAllowed() || (operation==5&&settings.raHardcoreMode)){
   finishState(false);return;
  }
  if(operation==5){
   finishState(loadStateImpl(false,reset));return;
  }
  stage=Stage::Writing;saved=SaveResult::Failed;
  saveStateImpl(true,false,&saved);
 }
 if(stage==Stage::Writing){
  auto result=saved.load();
  if(result!=SaveResult::Writing)finishState(result==SaveResult::Saved);
 }
}
static unsigned contrast(unsigned c){
 auto channel=[](unsigned n){
  float v=(n&255)/255.f;
  return v<=.04045f?v/12.92f:std::pow((v+.055f)/1.055f,2.4f);
 };
 const float lum=.2126f*channel(c>>16)+.7152f*channel(c>>8)+.0722f*channel(c);
 return lum>.20f?0x17171c:0xfffcf6;
}
static unsigned blendRgb(unsigned base,unsigned fill,float t){
 unsigned rgb=0;
 for(int shift:{0,8,16})
  rgb|=unsigned((base>>shift&255)*(1-t)+(fill>>shift&255)*t+.5f)<<shift;
 return rgb;
}
static void roundedFill(int x,int y,int w,int h,int radius,unsigned color,bool highlight=false){
 for(int j=0;j<h;j++)for(int i=0;i<w;i++){
  int dx=std::max(0,radius-1-std::min(i,w-1-i));
  int dy=std::max(0,radius-1-std::min(j,h-1-j));
  float coverage=(dx&&dy)?std::clamp(radius-.5f-std::sqrt(float(dx*dx+dy*dy)),0.f,1.f):1.f;
  if(coverage<=0)continue;
  auto &v=canvas[(y+j)*640+x+i];
  auto rgb=v&0xffffff;
  unsigned fill=highlight && (rgb==p[6]||rgb==p[7])?pressedInk:color;
  v=0xff000000|(coverage==1?fill:blendRgb(rgb,fill,coverage));
 }
}
static void insetButton(int x,int y,int w,int h){
 roundedFill(x+7,y+7,w-14,h-14,10,p[7],true);
}
// Cache the spiral's coverage independently of the current theme.
static void drawLogo(){
 static constexpr int size=44;
 static const auto mask=[]{
  std::array<float,size*size> coverage{};
  for(int i=0;i<=960;i++){
   const float t=i/960.f, a=-15.70796327f*t;
   const float r=16.f*(1.09f-.98f*t);
   const float cx=21+r*std::cos(a),cy=23+.93f*r*std::sin(a);
   for(int y=int(cy)-2;y<=int(cy)+2;y++)
    for(int x=int(cx)-2;x<=int(cx)+2;x++){
     if(x<0||x>=size||y<0||y>=size)continue;
     float dx=x+.5f-cx,dy=y+.5f-cy;
     float opacity=std::min(1.f,1.67f-std::sqrt(dx*dx+dy*dy));
     auto& value=coverage[y*size+x];
     value=std::max(value,opacity);
    }
  }
  return coverage;
 }();
 for(int y=0;y<size;y++)
  for(int x=0;x<size;x++){
   const float dx=std::max(0.f,std::abs(x-21.5f)-12);
   const float dy=std::max(0.f,std::abs(y-21.5f)-12);
   float round=std::clamp(10.5f-std::sqrt(dx*dx+dy*dy),0.f,1.f);
   auto tile=blendRgb(p[2],p[7],round);
   background[(18+y)*640+24+x]=0xff000000|blendRgb(tile,p[8],mask[y*size+x]);
  }
}
#include "duo_keyboard.h"
bool typing(){return keys::open;}
struct LcdArea {
 int x,y,scale;
 int width() const {return 48*scale;}
 int height() const {return 32*scale;}
};
static constexpr LcdArea panelLcd{176,140,6};
// Largest whole-pixel zoom with a clear margin on all four sides.
static constexpr int zoom=13;
static constexpr LcdArea largeLcd{(640-48*zoom)/2,(480-32*zoom)/2,zoom};
static unsigned lcdPaper,lcdInk;

static void drawLcd(const LcdArea& area,bool solo){
 std::array<unsigned char,48*32> pixels;
 bool live=false;
 {
  std::lock_guard<std::mutex> l(lcdLock);
  if(valid && game_started){
   if(!(valid&(1u<<selected)))
    for(selected=0;selected<8;selected++)if(valid&(1u<<selected))break;
   std::copy_n(screens[selected],pixels.size(),pixels.begin());
   live=true;
  }
 }
 box(area.x,area.y,area.width(),area.height(),lcdPaper);
 const bool waiting=!live && game_started;
 // Game rows arrive bottom first. The menu bitmap is already in display order.
 for(int y=0;y<(waiting?22:32);y++)
  for(int x=0;x<48;x++)
   if(live ? pixels[(31-y)*48+x]==0 : menuPixels[y*48+x]=='#')
    box(area.x+x*area.scale,area.y+y*area.scale,area.scale,area.scale,lcdInk);
 if(waiting)label(320,area.y+27*area.scale,"WAITING FOR VMU",solo?4:2,lcdInk);
}
void update(){
 if(stage!=Stage::Idle)advanceState();
 if(stage==Stage::Idle&&!stateText.empty()&&(!game_started||getTimeMs()>=stateDeadline))stateText.clear();
 static int mode=-1,previous=-1,rate=0,lastSlot=-1;
 static int lastVmu=-1,lastPanel=-1,lastBacklight=-1;
 static bool lastSolo=false,lastGame=false;
 static u64 tick=0;
 static u32 frames=0;
 bool was=active.exchange(on.get());
 const bool solo=vmuOnly.get();
#ifdef __ANDROID__
 platform();
 const bool visible=showing();
#else
 const bool visible=enabled();
#endif
 if(!visible||solo||!canAccelerate())stopFast();
 if(keys::open&&gui_state!=GuiState::Settings)keys::finish();
 if(keys::panel&&visible){
#ifndef __ANDROID__
  platform();
#endif
  return;
 }
 const bool layoutChanged=lastSolo!=solo;
 if(layoutChanged||lastGame!=game_started||was!=enabled()){
  lastSolo=solo;lastGame=game_started;
  confirm=-1;notice.clear();dirty=true;
 }
 if(!visible||solo){
  std::lock_guard<std::mutex> l(input);
  if(buttonsEnabled){
   buttonsEnabled=false;held=-1;commands.clear();
   confirm=-1;notice.clear();muted=false;
   dirty=true;
  }
 }
 if(!visible){
#ifndef __ANDROID__
  platform();
#endif
  return;
 }
 const int level=vmuLevel(), surround=panelLevel(), maximum=backlight();
 if(lastVmu!=level||lastBacklight!=maximum){
  lcdPaper=shade(0xb6c194,level,maximum);
  lcdInk=shade(0x263327,level,maximum);
  lastVmu=level;
  dirty=true;
 }
 int press=-1;
 if(!solo){
  u64 now=getTimeMs();
  std::deque<int> q;
  {
   std::lock_guard<std::mutex> l(input);
   buttonsEnabled=true;press=held;q.swap(commands);
  }
  bool fastTapped=false;
  for(int id:q){
   if(stage!=Stage::Idle)break;
   if(id==1){fastTapped=!fastTapped;continue;}
   if((id==8||id==9)&&!notice.empty())continue;
   action(id,now);
  }
  if(stage!=Stage::Idle)press=operation;
  updateFast(press==1,fastTapped);
  static bool lastFast=false;
  if(lastFast!=settings.input.fastForwardMode){
   lastFast=settings.input.fastForwardMode;dirty=true;
  }
  if(layoutChanged||mode!=style.get()||lastPanel!=surround||lastBacklight!=maximum){
   static Palette theme;
   if(mode!=style.get()){mode=style;theme=palette(mode);}
   lastPanel=surround;
   p=theme;
   for(auto& color:p)color=shade(color,surround,maximum);
   pressedInk=shade(contrast(theme[7]),surround,maximum);
   dirty=true;
   auto it=background.begin();
   for(unsigned r:runs)it=std::fill_n(it,r&4095,p[r>>12]|0xff000000);
   drawLogo();
  }
  if(now>=tick+1000){
   rate=int((MainFrameCount-frames)*1000.0/(now-tick)+0.5);frames=MainFrameCount;tick=now;dirty=true;
  }
  if(stage==Stage::Idle&&!notice.empty()&&now>=until){notice.clear();confirm=-1;dirty=true;}
  if(previous!=int(gui_state)||lastSlot!=config::SavestateSlot){
   previous=int(gui_state);lastSlot=config::SavestateSlot;confirm=-1;notice.clear();dirty=true;
  }
 }
 lastBacklight=maximum;
 bool full=dirty.exchange(false);
 bool fresh=lcdChanged.exchange(false);
 if(full||fresh){
  const auto& lcd=solo?largeLcd:panelLcd;
  if(full&&solo)canvas.fill(0xff000000|lcdPaper);
  if(full&&!solo){
  canvas=background;
  auto title=game_started?settings.content.title:"EasyCast";
  if(title.empty())title=get_file_basename(settings.content.fileName);
  if(title.empty())title="Dreamcast";
  for(char& c:title)if(c=='_')c=' ';
  if(title.size()>22)title=title.substr(0,19)+"...";
  if(title.find_first_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789")==std::string::npos)title="Dreamcast";
  int scale=title.size()<=15?3:2;
  label(79+int((title.size()*6-1)*scale/2),40,title,scale,p[6]);
  label(403,40,std::to_string(std::clamp(rate,0,999))+" FPS",2,p[7]);
  time_t t=time(nullptr);char clock[12]={};
  if(auto tm=localtime(&t))strftime(clock,sizeof(clock),"%H:%M",tm);
  label(501,40,clock,2,p[6]);
  int reading=power.load(),charge=(reading&255)-1,status=reading>>8;
  if(charge>=0){
   // A narrow fuel gauge below the percentage keeps the charging icon legible.
   box(560,46,44,2,p[3]);
   box(560,46,44*charge/100,2,p[7]);
   label(status?576:582,39,std::to_string(charge)+"%",1,p[6]);
   if(status==1){
    for(int y=0;y<6;y++)box(596-y,33+y,4+y,1,p[7]);
    for(int y=0;y<6;y++)box(594,39+y,8-y,1,p[7]);
   }else if(status==2){
    box(591,38,3,3,p[7]);box(593,40,3,3,p[7]);
    for(int i=0;i<6;i++)box(595+i,40-i,2,2,p[7]);
   }
  }else label(582,40,"--",2,p[6]);
  std::string labels[]={gui_state==GuiState::Pause?"RESUME":"PAUSE","FAST FWD",muted?"UNMUTE":"MUTE","SAVE","SLOT "+std::to_string(lastSlot+1),"LOAD"};
  const int pressed=press==10?4:press;
  for(int i=0;i<6;i++){
   const int x=i<3?12:488,y=86+i%3*104;
   const bool active=i==confirm||(i==1&&settings.input.fastForwardMode)||(i==2&&muted);
   label(x+70,y+(i==4?46:66),i==confirm?"TAP AGAIN":labels[i],2,p[6]);
   if(i==pressed||active)insetButton(x,y,140,94);
  }
  if(pressed==6||pressed==7)insetButton(pressed==6?12:326,401,302,65);
  // Three LCD-colored pixels around the unchanged 48 x 32 matrix at 6x scale.
  box(168,132,304,208,p[10]);
  box(173,137,294,198,lcdPaper);
  }
  int prior=selected;
  drawLcd(lcd,solo);
  if(!solo&&(full||prior!=selected)){
   std::string vmu="VMU A1";vmu[4]+=selected/2;vmu[5]+=selected%2;
   if(notice.empty()){
    box(233,349,174,22,p[2]);
    label(320,360,vmu,2,p[7]);
   }else{
    box(198,344,244,32,p[2]);
    roundedFill(219,345,202,30,10,p[7]);
    label(320,360,notice,2,pressedInk);
   }
  }
  std::lock_guard<std::mutex> lock(video);
#if defined(__linux__) && !defined(__ANDROID__)
  publishedLayout=solo?PanelFrame::VmuOnly:PanelFrame::Dashboard;
#endif
  if(full||prior!=selected)display=canvas;
  else for(int y=lcd.y;y<lcd.y+lcd.height();y++)
   std::copy_n(&canvas[y*640+lcd.x],lcd.width(),&display[y*640+lcd.x]);
  ++version;
  changed.notify_one();
 }
#ifndef __ANDROID__
 platform();
#endif
}
}
