// SPDX-License-Identifier: GPL-2.0-or-later
#ifdef _WIN32
namespace duo {
static Frame pixels;
static unsigned serial;
static LRESULT CALLBACK windowProc(HWND h,UINT m,WPARAM w,LPARAM l){
 switch(m){
 case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
 case WM_LBUTTONDOWN:case WM_LBUTTONUP:{
  if(m==WM_LBUTTONDOWN)SetCapture(h);
  touch((short)LOWORD(l),(short)HIWORD(l),m==WM_LBUTTONDOWN);
  if(m==WM_LBUTTONUP)ReleaseCapture();
  return 0;
 }
 case WM_MOUSEMOVE:
  if(!keys::panel&&held==1&&hit((short)LOWORD(l),(short)HIWORD(l))!=1)touch(-1,-1,false);
  return 0;
 case WM_CAPTURECHANGED:case WM_CANCELMODE:touch(-1,-1,false);return 0;
 case WM_CLOSE:on=false;return 0;
 case WM_PAINT:{
  PAINTSTRUCT a;auto dc=BeginPaint(h,&a);BITMAPINFO bmi={};
  auto &b=bmi.bmiHeader;b.biSize=sizeof b;b.biWidth=640;b.biHeight=-480;b.biPlanes=1;b.biBitCount=32;
  SetDIBitsToDevice(dc,0,0,640,480,0,0,0,480,pixels.data(),&bmi,DIB_RGB_COLORS);
  EndPaint(h,&a);return 0;
 }
 }
 return DefWindowProcW(h,m,w,l);
}
void platform(){
 static HWND h=nullptr;
 if(!enabled()){if(h)DestroyWindow(h);h=nullptr;return;}
 if(!h){
  WNDCLASSW c={};c.lpfnWndProc=windowProc;c.hInstance=GetModuleHandleW(nullptr);c.lpszClassName=L"EasyCastDuo";c.hCursor=LoadCursor(nullptr,IDC_ARROW);
  RegisterClassW(&c);
  RECT r={0,0,640,480};DWORD flags=WS_CAPTION|WS_SYSMENU;
  AdjustWindowRectEx(&r,flags,FALSE,WS_EX_NOACTIVATE);
  h=CreateWindowExW(WS_EX_NOACTIVATE,c.lpszClassName,L"EasyCast Duo 0.3.2",flags,10,40,r.right-r.left,r.bottom-r.top,nullptr,nullptr,c.hInstance,nullptr);
  if(!h){on=false;return;}
  serial=0;ShowWindow(h,SW_SHOWNOACTIVATE);
 }
 MSG msg;
 while(PeekMessageW(&msg,h,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
 if(!keys::panel&&held>=0&&!(GetAsyncKeyState(VK_LBUTTON)&0x8000))touch(-1,-1,false);
 if(read(pixels.data(),serial)){
  InvalidateRect(h,nullptr,FALSE);UpdateWindow(h);}
 SYSTEM_POWER_STATUS status;
 static unsigned lastRead=0;
 if(lastRead!=serial && GetSystemPowerStatus(&status)){lastRead=serial;battery(status.BatteryLifePercent<=100?status.BatteryLifePercent:-1,status.ACLineStatus==1?((status.BatteryFlag&8)?1:status.BatteryLifePercent==100?2:0):0);}
}
}
#elif defined(__ANDROID__)
#include "duo_android.h"
#elif defined(__linux__)
#include "duo_linux.h"
#else
namespace duo { void platform(){} }
#endif
