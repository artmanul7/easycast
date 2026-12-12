// SPDX-License-Identifier: GPL-2.0-or-later
#include <android/native_window_jni.h>
#include <condition_variable>
#include <thread>
extern JavaVM* g_jvm;
namespace duo {
static std::mutex bridge;
static jobject listener=nullptr;
static jmethodID setLevel;
static std::atomic<int> sent{-1};

static std::thread presenter;
static bool stopping=false;


// Only the presenter waits for a display buffer. The emulator publishes the latest frame.
static void present(ANativeWindow* window){
 unsigned seen=0;
 auto previous=std::make_unique<Frame>();
 auto current=std::make_unique<Frame>();
 for(;;){
  {
   std::unique_lock<std::mutex> l(video);
   changed.wait(l,[&]{return stopping||version!=seen;});
   if(stopping)break;
   if(!version)continue;
   *current=display;
   seen=version;
  }
  int top=0, bottom=480;
  while(top<480&&!memcmp(&(*previous)[top*640],&(*current)[top*640],2560))top++;
  if(top==480)continue;
  while(bottom>top&&!memcmp(&(*previous)[(bottom-1)*640],&(*current)[(bottom-1)*640],2560))bottom--;
  ARect rect={0,top,640,bottom};
  ANativeWindow_Buffer buf{};
  if(ANativeWindow_lock(window,&buf,&rect)!=0)continue;
  if(buf.width==640&&buf.height==480&&buf.stride>=640){
   for(int y=std::max(0,rect.top);y<std::min(480,rect.bottom);y++){
    unsigned *dst=static_cast<unsigned*>(buf.bits)+y*buf.stride;
    const unsigned *src=current->data()+y*640;
    for(int x=0;x<640;x++){
     unsigned v=src[x];
     dst[x]=(v&0xff00ff00)|((v&255)<<16)|((v>>16)&255);
    }
   }
  }
  if(ANativeWindow_unlockAndPost(window)==0)previous.swap(current);
 }

 ANativeWindow_release(window);
}
static void disconnect(){
 attached=false;
 if(presenter.joinable()){
  {std::lock_guard<std::mutex> l(video);stopping=true;}
  changed.notify_one();presenter.join();
 }
}
void platform(){
 int value=enabled()?backlight():0;
 int game=std::clamp(config::EasycastBrightness.get(),0,100);
 bool bottom=config::EasycastScreen.get()==1;
 int signature=value|(game<<8)|(int(bottom)<<16);
 if(sent==signature)return;
 std::lock_guard<std::mutex> l(bridge);
 if(!listener||sent==signature||!g_jvm)return;
 JNIEnv* env=nullptr;
 bool detach=g_jvm->GetEnv((void**)&env,JNI_VERSION_1_6)!=JNI_OK;
 if(detach&&g_jvm->AttachCurrentThread(&env,nullptr)!=JNI_OK)return;
 env->CallVoidMethod(listener,setLevel,value,game,jboolean(bottom));
 if(env->ExceptionCheck()){env->ExceptionDescribe();env->ExceptionClear();}else sent=signature;
 if(detach)g_jvm->DetachCurrentThread();
}
}
extern "C" JNIEXPORT void JNICALL Java_com_flycast_emulator_Duo_connect(JNIEnv* e,jobject obj,jboolean start){
 std::lock_guard<std::mutex> l(duo::bridge);
 if(duo::listener)e->DeleteGlobalRef(duo::listener);
 duo::listener=start?e->NewGlobalRef(obj):nullptr;
 if(start)duo::setLevel=e->GetMethodID(e->GetObjectClass(obj),"setLevel","(IIZ)V");
 duo::sent=-1;
}
extern "C" JNIEXPORT void JNICALL Java_com_flycast_emulator_Duo_surface(JNIEnv* e,jclass,jobject surface){
 duo::disconnect();
 if(!surface)return;
 auto w=ANativeWindow_fromSurface(e,surface);
 if(!w)return;
 if(ANativeWindow_setBuffersGeometry(w,640,480,WINDOW_FORMAT_RGBA_8888)!=0){
  ANativeWindow_release(w);return;
 }
 duo::stopping=false;duo::attached=true;duo::dirty=true;
 duo::presenter=std::thread(duo::present,w);
}
extern "C" JNIEXPORT void JNICALL Java_com_flycast_emulator_Duo_touch(JNIEnv*,jclass,jint x,jint y,jint action){
 if(action==2){
  std::lock_guard<std::mutex> l(duo::input);
  if(duo::held==1&&duo::hit(x,y)!=1){duo::held=-1;duo::dirty=true;}
 }else duo::touch(x,y,action==0);
}
extern "C" JNIEXPORT void JNICALL Java_com_flycast_emulator_Duo_battery(JNIEnv*,jclass,jint percent,jint status){
 duo::battery(percent,status);
}
