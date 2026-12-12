// SPDX-License-Identifier: GPL-2.0-or-later
// Included once inside namespace duo. Input stays in the GUI thread.
namespace keys {
bool open=false,panel=false;
static bool upper=false,symbols=false;
static int focus=10;
std::atomic<int> tapped{-1};
static std::string draft;
static bool redraw=true;

static constexpr char layout[][41]={
 "1234567890" "qwertyuiop" "asdfghjkl-" "zxcvbnm,._",
 "1234567890" "QWERTYUIOP" "ASDFGHJKL-" "ZXCVBNM,._",
 "!@#$%^&*()" "-_=+[]{}\\|" ";:'\",.<>/?" "\x60~12345678"
};
static std::string caption(int index){
 if(index<40)return std::string(1,layout[symbols?2:upper][index]);
 const char* special[]={"Shift",symbols?"ABC":"#+=","Space","Del","Cancel","OK"};
 return special[index-40];
}
int at(int x,int y){
 if(x<10||x>=630||y<96||y>=466)return -1;
 int row=(y-96)/74;
 return row*10+(x-10)*(row==4?6:10)/620;
}
static void finish(){
 std::fill(draft.begin(),draft.end(),'\0');
 draft.clear();open=false;panel=false;redraw=true;tapped=-1;dirty=true;
}
// Extra 5x7 glyphs for printable ASCII in addition to the Classic font.
static const unsigned char* glyph(unsigned char c){
 static const unsigned char lower[][5]={
 {32,84,84,84,120},{127,72,68,68,56},{56,68,68,68,32},{56,68,68,72,127},
 {56,84,84,84,24},{8,126,9,1,2},{12,82,82,82,62},{127,8,4,4,120},
 {0,68,125,64,0},{32,64,68,61,0},{127,16,40,68,0},{0,65,127,64,0},
 {124,4,24,4,120},{124,8,4,4,120},{56,68,68,68,56},{124,20,20,20,8},
 {8,20,20,24,124},{124,8,4,4,8},{72,84,84,84,32},{4,63,68,64,32},
 {60,64,64,32,124},{28,32,64,32,28},{60,64,48,64,60},{68,40,16,40,68},
 {12,80,80,80,60},{68,100,84,76,68}};
 if(c>='a'&&c<='z')return lower[c-'a'];
 const char* orig="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 :.%/-";
 if(auto pos=strchr(orig,c))return glyphs[pos-orig];
 const char* extra="!@#$^&*()_=+[]{}\\|;'\",<>?\x60~";
 static const unsigned char bits[][5]={
 {0,0,95,0,0},{62,65,93,85,30},{20,127,20,127,20},{36,42,127,42,18},
 {4,2,1,2,4},{54,73,85,34,80},{20,8,62,8,20},{0,28,34,65,0},{0,65,34,28,0},
 {64,64,64,64,64},{20,20,20,20,20},{8,8,62,8,8},{0,127,65,65,0},{0,65,65,127,0},
 {8,54,65,65,0},{0,65,65,54,8},{2,4,8,16,32},{0,0,127,0,0},{0,64,54,0,0},
 {0,0,3,0,0},{0,3,0,3,0},{0,64,48,0,0},{8,20,34,65,0},{0,65,34,20,8},
 {2,1,81,9,6},{0,1,2,4,0},{8,4,8,16,8}};
 auto pos=strchr(extra,c);
 return pos?bits[pos-extra]:bits[24];
}
static void text(int x,int y,const std::string& value,int size,unsigned ink){
 x-=(6*(int)value.size()-1)*size/2;
 y-=7*size/2;
 for(unsigned char c:value){
  auto g=glyph(c);
  for(int i=0;i<5;i++)for(int j=0;j<7;j++)
   if(g[i]&(1<<j))box(x+i*size,y+j*size,size,size,ink);
  x+=6*size;
 }
}
static void render(const std::string& preview,bool secret){
 const Palette colors=palette(style.get());
 canvas.fill(0xff000000|colors[0]);
 box(14,12,612,66,colors[2]);
 text(72,45,secret?"Password":"Username",2,colors[6]);
 box(134,22,2,44,colors[5]);
 text(380,45,preview,3,colors[6]);
 for(int i=0;i<46;i++){
  int row=i/10,col=i%10,n=row==4?6:10;
  int x=10+col*620/n,y=96+row*74,w=(col+1)*620/n-col*620/n;
  bool active=focus==i;
  box(x+3,y+3,w-6,68,active?colors[7]:colors[5]);
  if(!active)box(x+5,y+5,w-10,64,colors[2]);
  text(x+w/2,y+37,caption(i),i<40?4:2,active?contrast(colors[7]):colors[6]);
 }
 std::lock_guard<std::mutex> guard(video);
#if defined(__linux__) && !defined(__ANDROID__)
 publishedLayout=PanelFrame::Keyboard;
#endif
 display=canvas;++version;changed.notify_one();
}
static void move(int dx,int dy){
 int row=focus/10,col=focus%10;
 int old=row==4?6:10;
 row=(row+dy+5)%5;
 int count=row==4?6:10;
 focus=row*10+(((2*col+1)*count/(old*2))+dx+count)%count;
 redraw=true;
}
} // namespace keys

void loginField(const char* name,std::string* user,char* password,size_t capacity){
 using namespace keys;
 const bool secret=password!=nullptr;
 ImGui::PushID(name);
 const char* modal=secret?"Password###entry":"Username###entry";
 std::string shown=secret?std::string(strlen(password),'*'):*user;
 if(ImGui::Button("##edit",ImVec2(ImGui::CalcItemWidth(),ImGui::GetFrameHeight()))){
  draft=secret?std::string(password):*user;
  focus=10;upper=symbols=false;open=redraw=true;tapped=-1;
  ImGui::OpenPopup(modal);
 }
 const ImVec2 min=ImGui::GetItemRectMin(),max=ImGui::GetItemRectMax();
 auto draw=ImGui::GetWindowDrawList();
 draw->PushClipRect(min,max,true);
 draw->AddText(ImVec2(min.x+6,min.y+ImGui::GetStyle().FramePadding.y),ImGui::GetColorU32(ImGuiCol_Text),shown.c_str());
 draw->PopClipRect();
 ImGui::SameLine();ImGui::TextUnformatted(name);
 bool second=showing()&&config::EasycastScreen.get()!=1;
#if defined(__linux__) && !defined(__ANDROID__)
 if(gameConnector())second=showing()&&gameConnector()==2;
#endif
 ImVec2 screen=ImGui::GetIO().DisplaySize;
 ImGui::SetNextWindowPos({screen.x/2,screen.y/2},ImGuiCond_Always,{.5f,.5f});
 ImGui::SetNextWindowSize({std::min(screen.x-12,uiScaled(680.f)),0});
 if(ImGui::BeginPopupModal(modal,nullptr,ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoMove)){
  if(panel!=second){panel=second;dirty=redraw=true;}
  std::string preview=secret?std::string(draft.size(),'*'):draft;
  if(preview.size()>24)preview=preview.substr(preview.size()-24);
  ImGui::TextUnformatted(preview.empty()?"_":preview.c_str());
  int key=tapped.exchange(-1);
  if(!ImGui::IsWindowAppearing()){
   auto pressed=[](ImGuiKey a,ImGuiKey b){return ImGui::IsKeyPressed(a)||ImGui::IsKeyPressed(b);};
   if(pressed(ImGuiKey_LeftArrow,ImGuiKey_GamepadDpadLeft))move(-1,0);
   if(pressed(ImGuiKey_RightArrow,ImGuiKey_GamepadDpadRight))move(1,0);
   if(pressed(ImGuiKey_UpArrow,ImGuiKey_GamepadDpadUp))move(0,-1);
   if(pressed(ImGuiKey_DownArrow,ImGuiKey_GamepadDpadDown))move(0,1);
   if(ImGui::IsKeyPressed(ImGuiKey_GamepadFaceDown,false))key=focus;
   if(ImGui::IsKeyPressed(ImGuiKey_Backspace))key=43;
   if(ImGui::IsKeyPressed(ImGuiKey_Enter,false))key=45;
   if(pressed(ImGuiKey_Escape,ImGuiKey_GamepadFaceRight))key=44;
   for(auto ch:ImGui::GetIO().InputQueueCharacters)
    if(ch>=32&&ch<=126&&draft.size()+1<capacity){draft+=char(ch);redraw=true;}
  }
  if(panel)ImGui::TextWrapped("Use the lower screen or gamepad. Choose OK to keep changes.");
  else{
   float width=ImGui::GetContentRegionAvail().x,gap=ImGui::GetStyle().ItemSpacing.x;
   float height=std::min(uiScaled(55.f),std::max(22.f,(screen.y-125.f)/5.f));
   for(int i=0;i<46;i++){
    int count=i<40?10:6;
    if(i%10)ImGui::SameLine();
    ImGui::PushID(i);
    ImGui::PushStyleColor(ImGuiCol_Button,ImGui::GetStyleColorVec4(focus==i?ImGuiCol_ButtonActive:ImGuiCol_Button));
    // D-pad and confirm are handled above so a single press inserts one character.
    ImGui::PushItemFlag(ImGuiItemFlags_NoNav,true);
    if(ImGui::Button(caption(i).c_str(),{(width-gap*(count-1))/count,height}))key=i;
    ImGui::PopItemFlag();
    ImGui::PopStyleColor();
    ImGui::PopID();
   }
  }
  if(key>=0){
   focus=key;redraw=true;
   if(key==44||key==45){
    if(key==45){
     if(secret){memset(password,0,capacity);memcpy(password,draft.data(),std::min(capacity-1,draft.size()));}
     else *user=draft;
    }
    finish();ImGui::CloseCurrentPopup();
   }else if(key==40){upper=!upper;symbols=false;}
   else if(key==41)symbols=!symbols;
   else if(key==43){if(!draft.empty())draft.pop_back();}
   else if(draft.size()+1<capacity)draft+=key==42?' ':caption(key)[0];
  }
  if(panel&&redraw){
   preview=secret?std::string(draft.size(),'*'):draft;
   if(preview.size()>24)preview.erase(0,preview.size()-24);
   render(preview,secret);redraw=false;
  }
  ImGui::EndPopup();
 }
 ImGui::PopID();
}
