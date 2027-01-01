#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <string>
#include <cstdio>
#include <cwchar>
#include "motion.hpp"
#include "frames.h"
#include "visual.hpp"
using namespace whale;

constexpr UINT TRAY_MSG=WM_APP+1;
constexpr UINT TIMER_ID=1;
enum Command { Pause=100, Follow=110, Park=111, Wander=112, Chase=113, S80=120,S120,S160,S220, Gap30=130,Gap60,Gap100,Gap160, A100=140,A75,A50, F30=150,F60, Fullscreen=160, Demo=170,DemoTapL,DemoTapR,DemoDrag,DemoScroll,DemoHappy,DemoVolume,DemoDizzy,DemoOpen,DemoSleep,DemoWake, Quit=199 };

struct App {
 HINSTANCE inst=nullptr;
 HWND hwnd=nullptr;
 HDC screen=nullptr, mem=nullptr;
 HBITMAP dib=nullptr; HGDIOBJ oldBitmap=nullptr;
 const uint8_t *assets=nullptr; uint8_t *pixels=nullptr;
 HICON trayIcon=nullptr;
 NOTIFYICONDATAW tray{};
 bool shown=false,paused=false,hideFullscreen=true, trayAdded=false;
 int width=120,height=130,gap=12,opacity=255,fps=60,lastFrame=-1,lastX=INT_MIN,lastY=INT_MIN,currentTimer=0;
 double prevTime=0, nextFullscreen=0,nextContext=0;
 IAudioEndpointVolume* endpoint=nullptr; bool com=false,volKnown=false;float prevVolume=0; DWORD lastForegroundPID=0; Visual lastVisual{};
 bool blocked=false;
 Mode mode=Mode::Follow;
 State motion;
 std::wstring ini;
 HANDLE mutex=nullptr;
 FILE* diagnostic=nullptr; double diagStart=0,diagNext=0;
 UINT taskbarMessage=0; bool clickL=false,clickR=false; double scroll=0;
 static double now(){return GetTickCount64()/1000.0;}
 void readSettings(){
   wchar_t path[32768];DWORD n=GetModuleFileNameW(nullptr,path,32768);std::wstring p(path,n);
   auto slash=p.find_last_of(L"\\/");ini=p.substr(0,slash+1)+L"WhaleCursorNine.ini";
   auto get=[&](const wchar_t* key,int def){return (int)GetPrivateProfileIntW(L"Cursor",key,def,ini.c_str());};
   width=std::clamp(get(L"Width",120),64,260);height=width*ASSET_H/ASSET_W;
   gap=std::clamp(get(L"Gap",12),4,220);opacity=std::clamp(get(L"Opacity",255),100,255);
   fps=get(L"FPS",60)==30?30:60;hideFullscreen=get(L"HideFullscreen",1)!=0;
   mode=Mode(std::clamp(get(L"Mode",0),0,3));
 }
 void saveSettings(){
   auto put=[&](const wchar_t* k,int v){auto value=std::to_wstring(v);WritePrivateProfileStringW(L"Cursor",k,value.c_str(),ini.c_str());};
   put(L"Width",width);put(L"Gap",gap);put(L"Opacity",opacity);put(L"FPS",fps);put(L"HideFullscreen",hideFullscreen?1:0);put(L"Mode",static_cast<int>(mode));
 }
 bool loadAssets(){
   HRSRC res=FindResourceW(inst,MAKEINTRESOURCEW(101),RT_RCDATA);
   if(!res||SizeofResource(inst,res)!=(DWORD)(ASSET_W*ASSET_H*4*ASSET_COUNT))return false;
   HGLOBAL data=LoadResource(inst,res);assets=static_cast<const uint8_t*>(LockResource(data));return assets!=nullptr;
 }
 bool allocate(){
   if(!screen)screen=GetDC(nullptr);
   if(!mem&&screen)mem=CreateCompatibleDC(screen);
   if(!mem)return false;
   if(dib){SelectObject(mem,oldBitmap);DeleteObject(dib);dib=nullptr;oldBitmap=nullptr;pixels=nullptr;}
   BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=width;bi.bmiHeader.biHeight=-height;
   bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
   void *bits=nullptr;dib=CreateDIBSection(screen,&bi,DIB_RGB_COLORS,&bits,nullptr,0);
   if(!dib||!bits)return false;
   oldBitmap=SelectObject(mem,dib);pixels=static_cast<uint8_t*>(bits);lastFrame=-1;
   return true;
 }
 void draw(const Visual& v){
   int f=v.sprite;
   const uint8_t* src=assets+size_t(f)*ASSET_W*ASSET_H*4;
   // Bilinear scale premultiplied BGRA; source alpha is preserved, avoiding dark fringes.
   double c=std::cos(v.angle),s=std::sin(v.angle);
   for(int y=0;y<height;y++){
     
     for(int x=0;x<width;x++){
       double X=x+.5-width*.5-v.dx,Y=y+.5-height*.5-v.dy;
       double sx=((X*c+Y*s)/v.scaleX+width*.5)*ASSET_W/width-.5;
       double sy=((-X*s+Y*c)/v.scaleY+height*.5)*ASSET_H/height-.5;
       auto* o=pixels+(y*width+x)*4;if(sx<0||sy<0||sx>ASSET_W-1||sy>ASSET_H-1){o[0]=o[1]=o[2]=o[3]=0;continue;}
       int x0=int(sx),x1=std::min(x0+1,ASSET_W-1),fx=int((sx-x0)*256);
       int y0=int(sy),y1=std::min(y0+1,ASSET_H-1),fy=int((sy-y0)*256);
       const auto* a=src+(y0*ASSET_W+x0)*4;const auto* b=src+(y0*ASSET_W+x1)*4;const auto* c=src+(y1*ASSET_W+x0)*4;const auto* d=src+(y1*ASSET_W+x1)*4;
       for(int k=0;k<4;k++)o[k]=uint8_t(((a[k]*(256-fx)+b[k]*fx)*(256-fy)+(c[k]*(256-fx)+d[k]*fx)*fy+32768)>>16);
     }
   }
 }
 void hide(){
   if(shown){ShowWindow(hwnd,SW_HIDE);shown=false;}
   lastFrame=-1;
 }
 void timer(int ms){if(ms==currentTimer)return; KillTimer(hwnd,TIMER_ID);SetTimer(hwnd,TIMER_ID,ms,nullptr);currentTimer=ms;}
 bool isFullscreen(){
   if(!hideFullscreen)return false;
   HWND fg=GetForegroundWindow();if(!fg||fg==hwnd||IsIconic(fg)||!IsWindowVisible(fg))return false;
   wchar_t cls[128]{};GetClassNameW(fg,cls,128);
   if(!wcscmp(cls,L"Progman")||!wcscmp(cls,L"WorkerW")||!wcscmp(cls,L"Shell_TrayWnd")||!wcscmp(cls,L"Shell_SecondaryTrayWnd"))return false;
   MONITORINFO mi{sizeof(MONITORINFO)};if(!GetMonitorInfoW(MonitorFromWindow(fg,MONITOR_DEFAULTTONEAREST),&mi))return false;
   RECT r{};if(FAILED(DwmGetWindowAttribute(fg,DWMWA_EXTENDED_FRAME_BOUNDS,&r,sizeof(r)))&&!GetWindowRect(fg,&r))return false;
   RECT m=mi.rcMonitor;
   bool covers=r.left<=m.left+2&&r.top<=m.top+2&&r.right>=m.right-2&&r.bottom>=m.bottom-2;
   // An ordinary maximized window with auto-hidden taskbar should not count as a game.
   if(covers&&!IsZoomed(fg))return true;
   // Conventional maximized window may match an auto-hidden monitor; if it retains a caption, keep pet visible.
   if(covers && !(GetWindowLongPtrW(fg,GWL_STYLE)&WS_CAPTION))return true;
   RECT clip{};if(GetClipCursor(&clip)){
     const int vw=GetSystemMetrics(SM_CXVIRTUALSCREEN),vh=GetSystemMetrics(SM_CYVIRTUALSCREEN);
     int cw=clip.right-clip.left,ch=clip.bottom-clip.top;
     if(cw>0&&ch>0&&(cw<=16||ch<=16)&&(cw<vw||ch<vh))return true;
   }
   return false;
 }
 void render(const Visual& vis,int x,int y){
   int frame=vis.sprite;if(frame<0||frame>=ASSET_COUNT||!pixels)return;
   bool same=frame==lastFrame&&std::abs(vis.angle-lastVisual.angle)<.008&&std::abs(vis.scaleX-lastVisual.scaleX)<.008&&std::abs(vis.scaleY-lastVisual.scaleY)<.008&&std::abs(vis.dx-lastVisual.dx)<.45&&std::abs(vis.dy-lastVisual.dy)<.45;
   if(same&&shown){
     if(x!=lastX||y!=lastY)SetWindowPos(hwnd,HWND_TOPMOST,x,y,0,0,SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOOWNERZORDER);
   }else{
     draw(vis);lastVisual=vis;POINT at{x,y},src{0,0};SIZE sz{width,height};BLENDFUNCTION blend{AC_SRC_OVER,0,(BYTE)opacity,AC_SRC_ALPHA};
     if(UpdateLayeredWindow(hwnd,screen,&at,&sz,mem,&src,0,&blend,ULW_ALPHA)){
       lastFrame=frame;
       if(!shown){SetWindowPos(hwnd,HWND_TOPMOST,x,y,width,height,SWP_NOACTIVATE|SWP_NOOWNERZORDER);ShowWindow(hwnd,SW_SHOWNOACTIVATE);shown=true;}
     }else {hide();return;}
   }
   lastX=x;lastY=y;
 }
 void tick(){
   if(paused){hide();timer(250);return;}
   double t=now();
   if(t>=nextFullscreen){blocked=isFullscreen();nextFullscreen=t+.25;}
   if(blocked){hide();motion.initialized=false;timer(250);return;}
   POINT p{};if(!GetPhysicalCursorPos(&p)&&!GetCursorPos(&p)){hide();motion.initialized=false;timer(250);return;}
   POINT anchor=p;if(mode!=Mode::Follow&&mode!=Mode::Chase&&motion.initialized){anchor.x=LONG(motion.pos.x+width/2);anchor.y=LONG(motion.pos.y+height/2);}
   HMONITOR mon=MonitorFromPoint(anchor,MONITOR_DEFAULTTONEAREST);MONITORINFO mi{sizeof(MONITORINFO)};
   if(!GetMonitorInfoW(mon,&mi)){hide();return;}
   RECT a=mi.rcWork;
   Input i{{double(p.x),double(p.y)},{double(a.left),double(a.top),double(a.right),double(a.bottom)},t,prevTime>0?t-prevTime:.016,width,height,gap,
    (GetAsyncKeyState(VK_LBUTTON)&0x8000)!=0,(GetAsyncKeyState(VK_RBUTTON)&0x8000)!=0,mode};
   i.clickL=clickL;i.clickR=clickR;i.scroll=scroll;clickL=clickR=false;scroll=0;prevTime=t;
   if(t>=nextContext){nextContext=t+.25;float volume=0;
    if(endpoint&&SUCCEEDED(endpoint->GetMasterVolumeLevelScalar(&volume))){i.volumeChanged=volKnown&&std::abs(volume-prevVolume)>.002f;prevVolume=volume;volKnown=true;}
    DWORD pid=0;HWND fg=GetForegroundWindow();if(fg&&fg!=hwnd)GetWindowThreadProcessId(fg,&pid);if(pid&&pid!=GetCurrentProcessId()){i.appOpened=lastForegroundPID&&pid!=lastForegroundPID;lastForegroundPID=pid;}
   }
   motion.tick(i);
   Visual vis=visual(motion,t,width,height);
   render(vis,int(std::lround(motion.pos.x)),int(std::lround(motion.pos.y)));
   if(diagnostic){if(t-diagStart>15){fclose(diagnostic);diagnostic=nullptr;}else if(t>=diagNext){RECT actual{};GetWindowRect(hwnd,&actual);fprintf(diagnostic,"%.3f cursor=%ld,%ld center=%.1f,%.1f window=%ld,%ld speed=%.1f yaw=%.3f mode=%d\n",t-diagStart,p.x,p.y,motion.center.x,motion.center.y,actual.left,actual.top,motion.travel,motion.yaw,int(mode));fflush(diagnostic);diagNext=t+.15;}}
   timer(motion.anim==Anim::Wait&&!motion.moving?55:fps==60?16:33);
 }
 void addTray(){
   tray={};tray.cbSize=sizeof(tray);tray.hWnd=hwnd;tray.uID=1;tray.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP;
   tray.uCallbackMessage=TRAY_MSG;tray.hIcon=trayIcon;lstrcpynW(tray.szTip,L"大肥魚 2D 九方向 · 右鍵設定",_countof(tray.szTip));
   trayAdded=Shell_NotifyIconW(NIM_ADD,&tray)!=FALSE;
 }
 void changeSize(int w){
   width=w;height=width*ASSET_H/ASSET_W;
   if(!allocate()){MessageBoxW(nullptr,L"無法建立圖像緩衝區。",L"大肥魚 Cursor",MB_ICONERROR);paused=true;}
   saveSettings();tick();
 }
 void cmd(UINT id){
   if(id==Pause){paused=!paused;motion.initialized=false;tick();return;}
   if(id>=Follow&&id<=Chase){mode=Mode(id-Follow);motion.nextWander=0;if(mode==Mode::Follow||mode==Mode::Chase)motion.initialized=false;}
   if(id>=S80&&id<=S220){const int vals[]={80,120,160,220};changeSize(vals[id-S80]);return;}
   if(id>=Gap30&&id<=Gap160){const int vals[]={12,40,80,140};gap=vals[id-Gap30];}
   if(id>=A100&&id<=A50){const int vals[]={255,191,128};opacity=vals[id-A100];lastFrame=-1;}
   if(id==F30)fps=30;if(id==F60)fps=60;
   if(id==Fullscreen){hideFullscreen=!hideFullscreen;nextFullscreen=0;blocked=false;}
   if(id>=Demo&&id<=DemoWake){paused=false;const Anim aa[]={Anim::Run,Anim::Jump,Anim::Wave,Anim::Drag,Anim::Review,Anim::Happy,Anim::Volume,Anim::Dizzy,Anim::Open,Anim::Wait,Anim::Wake};motion.trigger(aa[id-Demo],now(),(id==DemoSleep?4.0:1.1));}
   if(id==Quit){DestroyWindow(hwnd);return;}
   saveSettings();tick();
 }
 void menu(){
   auto create=[](){return CreatePopupMenu();};auto m=create();auto modes=create();auto sizes=create();auto gaps=create();auto alpha=create();auto rates=create();
   auto item=[](HMENU m,UINT id,const wchar_t* title,bool checked=false){AppendMenuW(m,MF_STRING|(checked?MF_CHECKED:0),id,title);};
   item(m,Pause,paused?L"繼續":L"暫停",paused);
   item(modes,Follow,L"指針伴隨（Cat Cursor）",mode==Mode::Follow);item(modes,Chase,L"自然追逐（龍泡泡）",mode==Mode::Chase);item(modes,Park,L"原地停留",mode==Mode::Park);item(modes,Wander,L"自由散步",mode==Mode::Wander);
   AppendMenuW(m,MF_POPUP,(UINT_PTR)modes,L"活動模式");
   item(sizes,S80,L"小 (80px)",width==80);item(sizes,S120,L"中 (120px)",width==120);item(sizes,S160,L"大 (160px)",width==160);item(sizes,S220,L"特大 (220px)",width==220);
   AppendMenuW(m,MF_POPUP,(UINT_PTR)sizes,L"角色大小");
   item(gaps,Gap30,L"12px",gap==12);item(gaps,Gap60,L"40px",gap==40);item(gaps,Gap100,L"80px",gap==80);item(gaps,Gap160,L"140px",gap==140);
   AppendMenuW(m,MF_POPUP,(UINT_PTR)gaps,L"跟隨距離");
   item(alpha,A100,L"100%",opacity==255);item(alpha,A75,L"75%",opacity==191);item(alpha,A50,L"50%",opacity==128);
   AppendMenuW(m,MF_POPUP,(UINT_PTR)alpha,L"透明度");
   item(rates,F30,L"30 FPS",fps==30);item(rates,F60,L"60 FPS",fps==60);AppendMenuW(m,MF_POPUP,(UINT_PTR)rates,L"追蹤刷新率");
   item(m,Fullscreen,L"全屏／遊戲自動隱藏",hideFullscreen);auto demos=create();
   item(demos,Demo,L"跑步");item(demos,DemoTapL,L"左手點擊");item(demos,DemoTapR,L"右手點擊");item(demos,DemoDrag,L"拖拉");item(demos,DemoScroll,L"滾動");item(demos,DemoHappy,L"輕晃開心");item(demos,DemoVolume,L"音量變化");item(demos,DemoDizzy,L"猛烈晃動");item(demos,DemoOpen,L"開啟程式");item(demos,DemoSleep,L"睡覺");item(demos,DemoWake,L"醒來");AppendMenuW(m,MF_POPUP,(UINT_PTR)demos,L"動作預覽");
   AppendMenuW(m,MF_SEPARATOR,0,nullptr);item(m,Quit,L"退出");
   POINT p{};GetCursorPos(&p);SetForegroundWindow(hwnd);
   UINT selected=TrackPopupMenu(m,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,p.x,p.y,0,hwnd,nullptr);
   PostMessageW(hwnd,WM_NULL,0,0);DestroyMenu(m);if(selected)cmd(selected);
 }
 void audioInit(){
  HRESULT hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);com=SUCCEEDED(hr);
  if(!com)return;
  IMMDeviceEnumerator* en=nullptr;IMMDevice* device=nullptr;
  if(SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_INPROC_SERVER,__uuidof(IMMDeviceEnumerator),(void**)&en))){
   if(SUCCEEDED(en->GetDefaultAudioEndpoint(eRender,eMultimedia,&device))){
    device->Activate(__uuidof(IAudioEndpointVolume),CLSCTX_ALL,nullptr,(void**)&endpoint);device->Release();
   }en->Release();
  }
 }
 void cleanup(){
   if(endpoint)endpoint->Release();if(com)CoUninitialize();
   if(trayAdded)Shell_NotifyIconW(NIM_DELETE,&tray);
   if(dib){SelectObject(mem,oldBitmap);DeleteObject(dib);}
   if(mem)DeleteDC(mem);if(screen)ReleaseDC(nullptr,screen);
   if(trayIcon)DestroyIcon(trayIcon);if(diagnostic)fclose(diagnostic);if(mutex)CloseHandle(mutex);
 }
};
App app;
LRESULT CALLBACK WndProc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
 if(app.taskbarMessage&&msg==app.taskbarMessage){app.addTray();return 0;}
 switch(msg){
  case WM_INPUT: {RAWINPUT ri{};UINT size=sizeof(ri);if(GetRawInputData((HRAWINPUT)lp,RID_INPUT,&ri,&size,sizeof(RAWINPUTHEADER))!=(UINT)-1&&ri.header.dwType==RIM_TYPEMOUSE){auto f=ri.data.mouse.usButtonFlags;app.clickL|=(f&RI_MOUSE_LEFT_BUTTON_DOWN)!=0;app.clickR|=(f&RI_MOUSE_RIGHT_BUTTON_DOWN)!=0;if(f&RI_MOUSE_WHEEL)app.scroll+=double((SHORT)ri.data.mouse.usButtonData)/WHEEL_DELTA;}return DefWindowProcW(h,msg,wp,lp);}
  case WM_TIMER: if(wp==TIMER_ID)app.tick();return 0;
  case WM_NCHITTEST:return HTTRANSPARENT;
  case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
  case WM_ERASEBKGND:return 1;
  case TRAY_MSG:if(LOWORD(lp)==WM_RBUTTONUP||LOWORD(lp)==WM_CONTEXTMENU)app.menu();else if(LOWORD(lp)==WM_LBUTTONDBLCLK)app.cmd(Pause);return 0;
  case WM_DISPLAYCHANGE: app.motion.initialized=false;app.nextFullscreen=0;return 0;
  case WM_COMMAND:app.cmd(LOWORD(wp));return 0;
  case WM_CLOSE:DestroyWindow(h);return 0;
  case WM_DESTROY:KillTimer(h,TIMER_ID);PostQuitMessage(0);return 0;
 }
 return DefWindowProcW(h,msg,wp,lp);
}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,LPWSTR,int){
 app.inst=h;
 // Only read pointer coordinates and mouse button state. No keyboard hooks, process injection, network, installer, or cursor replacement.
 app.mutex=CreateMutexW(nullptr,FALSE,L"Local\\HomanWhaleCursorNine_v4");
 if(!app.mutex)return 1;
 if(GetLastError()==ERROR_ALREADY_EXISTS){HWND existing=FindWindowW(L"WhaleCursorNineClass",nullptr);if(existing)PostMessageW(existing,TRAY_MSG,1,WM_CONTEXTMENU);CloseHandle(app.mutex);return 0;}
 auto dpi=(BOOL(WINAPI*)(HANDLE))GetProcAddress(GetModuleHandleW(L"user32.dll"),"SetProcessDpiAwarenessContext");
 if(dpi)dpi((HANDLE)-4);else SetProcessDPIAware();
 app.readSettings();
 if(wcsstr(GetCommandLineW(),L"--diagnostic")){std::wstring log=app.ini.substr(0,app.ini.find_last_of(L"\\/")+1)+L"WhaleCursor2D-test.log";app.diagnostic=_wfopen(log.c_str(),L"wt");app.diagStart=App::now();}if(!app.loadAssets()){MessageBoxW(nullptr,L"角色資源無法讀取。",L"大肥魚 Cursor",MB_ICONERROR);app.cleanup();return 1;}
 app.trayIcon=(HICON)LoadImageW(h,MAKEINTRESOURCEW(1),IMAGE_ICON,32,32,LR_DEFAULTCOLOR);
 WNDCLASSW wc{};wc.lpfnWndProc=WndProc;wc.hInstance=h;wc.lpszClassName=L"WhaleCursorNineClass";wc.hIcon=app.trayIcon;
 if(!RegisterClassW(&wc)){app.cleanup();return 1;}
 app.hwnd=CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_TOPMOST|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,wc.lpszClassName,L"大肥魚 Cursor",WS_POPUP,0,0,app.width,app.height,nullptr,nullptr,h,nullptr);
 if(!app.hwnd||!app.allocate()){MessageBoxW(nullptr,L"無法啟動透明視窗。",L"大肥魚 Cursor",MB_ICONERROR);app.cleanup();return 1;}
 app.taskbarMessage=RegisterWindowMessageW(L"TaskbarCreated");app.addTray();
 if(!app.trayAdded){MessageBoxW(nullptr,L"無法建立系統匣圖示，程式已停止。",L"大肥魚 Cursor",MB_ICONERROR);DestroyWindow(app.hwnd);app.cleanup();return 1;}
 RAWINPUTDEVICE mouse{1,2,RIDEV_INPUTSINK,app.hwnd};RegisterRawInputDevices(&mouse,1,sizeof(mouse));app.audioInit();app.timer(16);app.tick();
 MSG msg{};while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
 app.cleanup();return 0;
}
