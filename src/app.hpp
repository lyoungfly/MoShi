#pragma once
#include "desktop.hpp"
#include "panel.hpp"
#include "music.hpp"
#include <shlobj.h>
#include <windowsx.h>
#include <limits>
constexpr UINT trayEvent=WM_APP+10, showPanel=WM_APP+11;
const wchar_t mainClass[]=L"MoShi_Seven_Panel_15";
const wchar_t fullClass[]=L"MoShi_Seven_Preview_1";
const wchar_t title[]=L"墨时 · 诗画七景";
double seconds(){
    using namespace std::chrono;
    static const auto origin=steady_clock::now();
    return duration<double>(steady_clock::now()-origin).count();
}
float localMinute(){
    SYSTEMTIME t;GetLocalTime(&t);return 60*t.wHour+t.wMinute+t.wSecond/60.f+t.wMilliseconds/60000.f;
}
struct App {
    Renderer& r;
    Desktop wall;
    Panel panel;State s;
    MusicPlayer music;
    bool musicSaveWarned=false;
    wstring settingsDir;
    HWND window=nullptr,canvas=nullptr,cinema=nullptr;
    Target preview,wide;
    HINSTANCE instance=GetModuleHandle(nullptr);
    UINT createdMsg=RegisterWindowMessageW(L"TaskbarCreated");
    float dpi=1,clock=0;
    double last=0,lastCheck=-1,next=0,fadeStart=-10;
    Frame before{};
    bool tray=false,locked=false,dirty=true,changing=false,refresh=false,shutting=false;
    unsigned retry=0;
    explicit App(Renderer& engine):r(engine){}
    int pix(int n)const{return int(lround(n*dpi));}
    void invalidate(){if(window)InvalidateRect(window,nullptr,FALSE);dirty=true;}
    Frame light(double now){
        Frame target=cycle(s.mode<0?s.minute:fixedTime[s.mode]);
        if(now>=fadeStart+1.3)return target;
        return mixFrame(before,target,smooth(float((now-fadeStart)/1.3)));
    }
    void select(int choice){
        double t=seconds();before=light(t);s.mode=choice;fadeStart=s.paused?t-2:t;
        invalidate();
    }
    // Key by resource number so reordering the cards keeps each painting's choice.
    void loadSettings(const wstring& dir){
        settingsDir=dir;
        auto file=dir+L"\\Seven.ini";
        s.musicEnabled=GetPrivateProfileIntW(L"Music",L"Enabled",1,file.c_str())!=0;
        auto vol=GetPrivateProfileIntW(L"Music",L"Volume",30,file.c_str());
        s.volume=(vol>=1&&vol<=100)?int(vol):30;
        for(int i=0;i<PaintingCount;i++)
            s.showPoem[i]=GetPrivateProfileIntW(L"ShowPoem",std::to_wstring(poems[i].resource).c_str(),0,file.c_str())==1;
    }
    void saveMusic(){
        if(settingsDir.empty()||musicSaveWarned)return;
        CreateDirectoryW(settingsDir.c_str(),nullptr);
        auto file=settingsDir+L"\\Seven.ini";
        if(!WritePrivateProfileStringW(L"Music",L"Enabled",s.musicEnabled?L"1":L"0",file.c_str())||
           !WritePrivateProfileStringW(L"Music",L"Volume",std::to_wstring(s.volume).c_str(),file.c_str())){
            musicSaveWarned=true;
            MessageBoxW(window,L"无法保存配乐设置，本次运行中仍可使用。",title,MB_ICONWARNING|MB_OK);
        }
    }
    void toggleMusic(){
        s.musicEnabled=!s.musicOn();s.previewSilent=false;
        saveMusic();invalidate();
    }
    void adjustVolume(int v){
        v=std::clamp(v,0,100);
        if(v>0)s.volume=v;
        s.musicEnabled=v>0;s.previewSilent=false;
        invalidate();
    }
    void dragVolume(LPARAM l){
        float x=GET_X_LPARAM(l)/dpi;
        adjustVolume(int(std::lround(100*(x-volumeLeft)/(volumeRight-volumeLeft))));
    }
    void syncAudio(double time){
        const bool visible=cinema||(IsWindowVisible(window)&&!IsIconic(window));
        const bool present=s.active?wall.on():visible;
        const bool play=present&&!shutting&&!locked&&!s.sleeping&&!s.paused&&s.musicOn();
        const bool failed=!music.follow(s.painting,play,s.volume,time);
        if(failed!=s.audioUnavailable){s.audioUnavailable=failed;invalidate();}
    }
    void togglePoem(){
        bool& on=s.showPoem[s.painting];
        on=!on;
        if(settingsDir.empty())return;
        CreateDirectoryW(settingsDir.c_str(),nullptr);
        auto key=std::to_wstring(poems[s.painting].resource);
        if(!WritePrivateProfileStringW(L"ShowPoem",key.c_str(),on?L"1":L"0",(settingsDir+L"\\Seven.ini").c_str())){
            settingsDir.clear();
            MessageBoxW(window,L"无法保存诗句设置，本次运行中仍可使用。",title,MB_ICONWARNING|MB_OK);
        }
    }
    void changePainting(int id){
        if(id==s.painting)return;
        try{
            r.choose(id);
            panel.times(r);
            s.painting=id;
        }catch(const std::exception&){
            if(r.current!=s.painting)r.choose(s.painting);
            MessageBoxW(window,L"无法加载这幅画，已保留上一幅。",title,MB_ICONWARNING|MB_OK);
        }
        invalidate();
    }
    void onError(const std::exception& ex){
        wchar_t buf[384]{};MultiByteToWideChar(CP_UTF8,0,ex.what(),-1,buf,384);
        wstring msg=L"无法将画面接入桌面。请确认资源管理器正在运行，并从本地文件夹正常打开墨时。\n\n";
        if(strstr(ex.what(),"WorkerW"))msg=L"Windows 没有分离桌面图标与背景，壁纸可能会被遮挡。已保留原背景，请稍后重试。";
        else msg+=buf;
        MessageBoxW(window,msg.c_str(),title,MB_OK|MB_ICONWARNING);
    }
    bool notify(bool enable){
        NOTIFYICONDATAW ni{sizeof(ni)};
        ni.hWnd=window;ni.uID=23;ni.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;
        ni.hIcon=(HICON)LoadImageW(instance,MAKEINTRESOURCEW(1),IMAGE_ICON,32,32,LR_SHARED);
        ni.uCallbackMessage=trayEvent;
        wcscpy(ni.szTip,L"墨时 · 诗画七景  |  单击打开，右击退出");
        if(enable&&!tray)tray=Shell_NotifyIconW(NIM_ADD,&ni);
        if(!enable&&tray){Shell_NotifyIconW(NIM_DELETE,&ni);tray=false;}
        return tray;
    }
    void displayPanel(){
        ShowWindow(window,IsIconic(window)?SW_RESTORE:SW_SHOW);
        SetForegroundWindow(window);invalidate();
    }
    void minimize(){
        if(s.active&&notify(true))ShowWindow(window,SW_HIDE);
        else ShowWindow(window,SW_MINIMIZE);
    }
    void attach(){
        if(!s.active&&legacyPlaying()){
            MessageBoxW(window,L"旧版墨时正在播放。请先在旧版托盘中停止桌面播放，再应用音乐版。\n两版可同时预览。",title,MB_ICONINFORMATION|MB_OK);
            return;
        }
        wall.start(r);
        if(!wall.healthy()){wall.stop();throw std::runtime_error("Invalid desktop order");}
        wall.draw(r,light(seconds()),clock,s.inscribed());
        DwmFlush();
        if(!wall.healthy()){wall.stop();throw std::runtime_error("Wallpaper layer was covered during setup");}
        s.active=true;s.previewSilent=false;notify(true);retry=0;invalidate();
    }
    void detach(){
        if(s.active||shutting){s.previewSilent=true;music.close();}
        s.active=false;wall.stop();notify(false);
        retry=0;refresh=false;invalidate();
    }
    void showFull(bool visible=true){
        if(cinema)return;
        MONITORINFO mi{sizeof(mi)};
        GetMonitorInfoW(MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST),&mi);
        RECT rc=mi.rcMonitor;int w=rc.right-rc.left,h=rc.bottom-rc.top;
        cinema=CreateWindowExW(WS_EX_TOOLWINDOW,fullClass,L"墨时 · 七景预览",WS_POPUP,rc.left,rc.top,w,h,window,nullptr,instance,this);
        if(!cinema)throw std::runtime_error("Fullscreen preview");
        r.create(wide,w,h,cinema);
        if(visible){ShowWindow(cinema,SW_SHOW);SetForegroundWindow(cinema);}
        dirty=true;
    }
    void closeFull(bool restore=true){
        if(!cinema)return;
        wide.reset();DestroyWindow(cinema);cinema=nullptr;
        if(!shutting&&restore)displayPanel();
    }
    void chooseRate(){
        HMENU list=CreatePopupMenu();
        for(int i=0;i<4;i++)AppendMenuW(list,MF_STRING|(i==s.rate?MF_CHECKED:0),100+i,(std::to_wstring(fpsList[i])+L" FPS").c_str());
        POINT p{pix(zone[Fps].x),pix(zone[Fps].y-4)};ClientToScreen(window,&p);
        int pick=TrackPopupMenu(list,TPM_LEFTALIGN|TPM_BOTTOMALIGN|TPM_RETURNCMD,p.x,p.y,0,window,nullptr);
        DestroyMenu(list);if(pick>=100&&pick<104)s.rate=pick-100;
    }
    void trayMenu(){
        HMENU menu=CreatePopupMenu();
        AppendMenuW(menu,MF_STRING,1,L"打开墨时");SetMenuDefaultItem(menu,1,FALSE);
        AppendMenuW(menu,MF_STRING,2,s.paused?L"继续播放":L"暂停动态");
        AppendMenuW(menu,MF_STRING|(s.inscribed()?MF_CHECKED:0),9,L"显示诗句与作者");
        wstring nowPlaying=wstring(L"画境配乐 · ")+songs[s.painting].title;
        AppendMenuW(menu,MF_STRING|(s.musicOn()?MF_CHECKED:0),10,nowPlaying.c_str());
        AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
        AppendMenuW(menu,MF_STRING|(s.mode<0?MF_CHECKED:0),3,L"随本地时间切换");
        for(int i=0;i<4;i++)AppendMenuW(menu,MF_STRING|(s.mode==i?MF_CHECKED:0),4+i,names[i]);
        AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
        AppendMenuW(menu,MF_STRING,8,L"退出并恢复原壁纸");
        POINT p;GetCursorPos(&p);SetForegroundWindow(window);
        int pick=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,window,nullptr);
        DestroyMenu(menu);PostMessageW(window,WM_NULL,0,0);
        if(pick==1)displayPanel();
        if(pick==2)act(Pause);
        if(pick==9)act(ShowPoem);
        if(pick==10)act(Sound);
        if(pick>=3&&pick<=7)select(pick-4);
        if(pick==8)quit();
    }
    void quit(){
        if(shutting)return;
        shutting=true;closeFull();detach();
        WTSUnRegisterSessionNotification(window);preview.reset();
        DestroyWindow(window);window=nullptr;
    }
    void act(Button id){
        try{
            if(id>=FirstCard&&id<=LastCard)changePainting(id-FirstCard);
            else if(id>=Morning&&id<=Night)select(id-Morning);
            else if(id==Auto)select(s.mode<0?s.current():-1);
            else if(id==Min||id==Hide)minimize();
            else if(id==Close){if(s.active)minimize();else quit();}
            else if(id==Pause){s.paused=!s.paused;fadeStart=-10;}
            else if(id==Full){if(cinema)closeFull();else showFull();}
            else if(id==Fps)chooseRate();
            else if(id==Quiet){s.quiet=!s.quiet;lastCheck=-1;}
            else if(id==ShowPoem)togglePoem();
            else if(id==Sound)toggleMusic();
            else if(id==Apply){if(s.active)detach();else attach();}
            else if(id==Quit)quit();
        }catch(const std::exception& ex){
            if(id==Apply)detach();
            if(id==Full)closeFull();
            onError(ex);
        }
        if(!shutting)invalidate();
    }
    Button hit(LPARAM lparam){
        int x=int(GET_X_LPARAM(lparam)/dpi),y=int(GET_Y_LPARAM(lparam)/dpi);
        for(int i=0;i<PaintingCount;i++)if(cardBox(i).hit(x,y))return Button(FirstCard+i);
        for(int id=Min;id<=Hide;id++)if((id!=Hide||s.active)&&zone[id].hit(x,y))return Button(id);
        return None;
    }
    void hover(Button id){
        if(s.hover!=id){s.hover=id;invalidate();}
        SetCursor(LoadCursor(nullptr,id==None?IDC_ARROW:IDC_HAND));
    }
    void drawPanel(){
        PAINTSTRUCT p;HDC dc=BeginPaint(window,&p);
        {
            Bitmap back(pix(panelW),pix(panelH),PixelFormat32bppPARGB);
            {Graphics g(&back);panel.paint(g,s,dpi);}
            Graphics screen(dc);screen.DrawImage(&back,0,0,pix(panelW),pix(panelH));
        }
        EndPaint(window,&p);
    }
    static LRESULT CALLBACK route(HWND h,UINT m,WPARAM w,LPARAM l){
        auto* app=(App*)GetWindowLongPtrW(h,GWLP_USERDATA);
        if(m==WM_NCCREATE){
            app=(App*)((CREATESTRUCTW*)l)->lpCreateParams;
            app->window=h;SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)app);
        }
        if(!app)return DefWindowProcW(h,m,w,l);
        return app->message(h,m,w,l);
    }
    void key(WPARAM w){
        if(w==VK_ESCAPE){if(cinema)closeFull();else act(Close);}
        else if(w==VK_SPACE)act(Pause);
        else if(w=='P')act(ShowPoem);
        else if(w=='M')act(Sound);
        else if(w==VK_OEM_PLUS||w==VK_ADD||w==VK_OEM_MINUS||w==VK_SUBTRACT){
            int step=(w==VK_OEM_PLUS||w==VK_ADD)?5:-5;
            adjustVolume((s.musicOn()?s.volume:0)+step);saveMusic();
        }
        else if(w=='F'||w==VK_F11)act(Full);
        else if(w=='0'||w=='A')select(-1);
        else if(w>='1'&&w<='4')select(int(w-'1'));
        else if(w==VK_RIGHT)select((s.current()+1)%4);
        else if(w==VK_LEFT)select((s.current()+3)%4);
        else if(w==VK_DOWN||w==VK_UP)act(Button(FirstCard+(s.painting+(w==VK_DOWN?1:PaintingCount-1))%PaintingCount));
        else if(w==VK_RETURN&&!cinema)act(Apply);
    }
    static LRESULT CALLBACK fullRoute(HWND h,UINT m,WPARAM w,LPARAM l){
        auto* app=(App*)GetWindowLongPtrW(h,GWLP_USERDATA);
        if(m==WM_NCCREATE){
            app=(App*)((CREATESTRUCTW*)l)->lpCreateParams;
            SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)app);
        }
        if(app){
            if(m==WM_ERASEBKGND)return 1;
            if(m==WM_CLOSE||m==WM_LBUTTONDOWN||m==WM_RBUTTONDOWN){app->closeFull();return 0;}
            if(m==WM_KEYDOWN&&!(l&(1<<30))){app->key(w);return 0;}
            if(m==WM_SETCURSOR){SetCursor(nullptr);return TRUE;}
            if(m==WM_PAINT)app->dirty=true;
        }
        return DefWindowProcW(h,m,w,l);
    }
    LRESULT message(HWND h,UINT m,WPARAM w,LPARAM l){
        if(m==createdMsg&&s.active){tray=false;refresh=true;return 0;}
        switch(m){
        case WM_ERASEBKGND:return 1;
        case WM_PAINT:drawPanel();return 0;
        case WM_SETCURSOR:if(LOWORD(l)==HTCLIENT){SetCursor(LoadCursor(nullptr,s.hover!=None?IDC_HAND:IDC_ARROW));return TRUE;}break;
        case WM_MOUSEMOVE:{
            if(s.pressed==Volume&&GetCapture()==h){dragVolume(l);return 0;}
            TRACKMOUSEEVENT tr={sizeof(tr),TME_LEAVE,h,0};TrackMouseEvent(&tr);hover(hit(l));return 0;
        }
        case WM_MOUSELEAVE:s.hover=None;invalidate();return 0;
        case WM_LBUTTONDOWN:{
            Button button=hit(l);
            if(button==None&&GET_Y_LPARAM(l)<pix(68)){
                ReleaseCapture();SendMessageW(h,WM_NCLBUTTONDOWN,HTCAPTION,0);
            }else if(button!=None){
                s.pressed=button;SetCapture(h);
                if(button==Volume)dragVolume(l);
            }
            return 0;
        }
        case WM_LBUTTONUP:{
            Button prev=s.pressed;s.pressed=None;
            if(GetCapture()==h)ReleaseCapture();
            if(prev==Volume){dragVolume(l);saveMusic();}
            else if(prev!=None&&hit(l)==prev)act(prev);
            return 0;
        }
        case WM_CAPTURECHANGED:
            if(s.pressed==Volume)saveMusic();
            s.pressed=None;return 0;
        case WM_LBUTTONDBLCLK:
            if(previewArea.hit(int(GET_X_LPARAM(l)/dpi),int(GET_Y_LPARAM(l)/dpi)))act(Full);
            return 0;
        case WM_KEYDOWN:if(!(l&(1<<30)))key(w);return 0;
        case WM_DISPLAYCHANGE:refresh=true;dirty=true;break;
        case WM_DPICHANGED:{
            auto suggested=(RECT*)l;
            if(canvas&&!changing)place(suggested->left,suggested->top,float(HIWORD(w))/96.f);
            return 0;
        }
        case WM_WTSSESSION_CHANGE:
            if(w==WTS_SESSION_LOCK){locked=true;lastCheck=-1;syncAudio(seconds());}
            if(w==WTS_SESSION_UNLOCK){locked=false;lastCheck=-1;dirty=true;}
            return 0;
        case WM_POWERBROADCAST:
            if(w==PBT_APMRESUMEAUTOMATIC||w==PBT_APMRESUMESUSPEND){dirty=true;lastCheck=-1;}
            return TRUE;
        case WM_TIMECHANGE:lastCheck=-1;dirty=true;return 0;
        case WM_QUERYENDSESSION:return TRUE;
        case WM_ENDSESSION:if(w)quit();return 0;
        case WM_CLOSE:act(Close);return 0;
        case WM_DESTROY:PostQuitMessage(0);return 0;
        case trayEvent:
            if(l==WM_LBUTTONUP||l==WM_LBUTTONDBLCLK)displayPanel();
            if(l==WM_RBUTTONUP)trayMenu();
            return 0;
        case showPanel:displayPanel();return 0;
        }
        return DefWindowProcW(h,m,w,l);
    }
    void place(int left,int top,float scale){
        changing=true;
        POINT center{left+pix(panelW/2),top+pix(panelH/2)};
        MONITORINFO mi{sizeof(mi)};GetMonitorInfoW(MonitorFromPoint(center,MONITOR_DEFAULTTONEAREST),&mi);
        auto area=mi.rcWork;
        dpi=std::min({scale,float(area.right-area.left-12)/panelW,float(area.bottom-area.top-12)/panelH});
        left=std::clamp(left,(int)area.left,(int)area.right-pix(panelW));
        top=std::clamp(top,(int)area.top,(int)area.bottom-pix(panelH));
        SetWindowPos(window,nullptr,left,top,pix(panelW),pix(panelH),SWP_NOZORDER|SWP_NOACTIVATE);
        int w=pix(previewArea.w),h=pix(previewArea.h);
        MoveWindow(canvas,pix(previewArea.x),pix(previewArea.y),w,h,FALSE);
        SetWindowRgn(canvas,CreateRoundRectRgn(0,0,w+1,h+1,pix(26),pix(26)),TRUE);
        r.create(preview,w,h,canvas);
        changing=false;invalidate();
    }
    void init(){
        s.painting=r.current;
        s.minute=localMinute();s.rate=r.software?0:2;
        panel.init(r);registerSurface();
        WNDCLASSW c{};c.style=CS_DBLCLKS;c.hInstance=instance;c.lpfnWndProc=route;
        c.hCursor=LoadCursor(nullptr,IDC_ARROW);c.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(1));
        c.lpszClassName=mainClass;RegisterClassW(&c);
        c.lpfnWndProc=fullRoute;c.lpszClassName=fullClass;RegisterClassW(&c);
        RECT area;SystemParametersInfoW(SPI_GETWORKAREA,0,&area,0);
        dpi=std::min({float(GetDpiForSystem())/96.f,float(area.right-area.left-18)/panelW,float(area.bottom-area.top-18)/panelH});
        int x=(area.right+area.left-pix(panelW))/2,y=(area.bottom+area.top-pix(panelH))/2;
        window=CreateWindowExW(WS_EX_APPWINDOW,mainClass,title,WS_POPUP|WS_CLIPCHILDREN|WS_SYSMENU|WS_MINIMIZEBOX,
            x,y,pix(panelW),pix(panelH),nullptr,nullptr,instance,this);
        if(!window)throw std::runtime_error("Cannot open control panel");
        int rounding=2;DwmSetWindowAttribute(window,33,&rounding,sizeof(rounding));
        MARGINS margin{1,1,1,1};DwmExtendFrameIntoClientArea(window,&margin);
        canvas=CreateWindowExW(0,surfaceClass,L"",WS_CHILD|WS_VISIBLE,0,0,64,64,window,nullptr,instance,nullptr);
        if(!canvas)throw std::runtime_error("Cannot open preview");
        place(x,y,dpi);
        WTSRegisterSessionNotification(window,NOTIFY_FOR_THIS_SESSION);
    }
    void maintenance(){
        float time=localMinute();
        if(int(time)!=int(s.minute))invalidate();
        s.minute=time;
        bool suspended=locked||(s.quiet&&otherFullscreen(window));
        if(s.sleeping!=suspended){s.sleeping=suspended;invalidate();}
        if(refresh&&cinema)closeFull();
        if(s.active&&(refresh||!wall.healthy())){
            try{attach();}
            catch(const std::exception& ex){
                wall.stop();
                if(++retry>=4){detach();displayPanel();onError(ex);}
            }
        }
        refresh=false;
    }
    void tick(double time){
        if(time-lastCheck>.65){maintenance();lastCheck=time;}
        bool visible=IsWindowVisible(window)&&!IsIconic(window);
        bool show=cinema||visible||s.active;
        bool still=s.paused||s.sleeping||!show;
        float delta=float(std::clamp(time-last,0.,.12));last=time;
        int fps=r.software?std::min(fpsList[s.rate],15):fpsList[s.rate];
        if(!still)clock+=delta;
        if(!locked&&show&&(!still||dirty)){
            auto f=light(time);
            if(cinema)r.draw(wide,f,clock,s.inscribed());
            else if(visible)r.draw(preview,f,clock,s.inscribed());
            if(s.active&&wall.on()&&(!cinema||dirty))wall.draw(r,f,clock,s.inscribed());
            dirty=false;
        }
        next=still?time+.25:std::max(time+.001,std::min(time,next)+1./fps);
        if(next<time+.002)next=time+1./fps;
    }
    int run(bool start){
        wchar_t base[MAX_PATH];
        if(SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,0,base)))
            loadSettings(wstring(base)+L"\\MoShi");
        init();
        if(start)act(Apply);
        if(!s.active||!tray)displayPanel();
        MSG msg;
        while(!shutting){
            while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
                if(msg.message==WM_QUIT)return 0;
                TranslateMessage(&msg);DispatchMessageW(&msg);
            }
            if(shutting)break;
            double t=seconds();
            if(t>=next||dirty)tick(t);
            syncAudio(seconds());
            DWORD sleep=(DWORD)std::clamp(ceil((next-seconds())*1000),1.,music.fading()?16.:250.);
            MsgWaitForMultipleObjectsEx(0,nullptr,sleep,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        }
        return 0;
    }
    ~App(){if(window&&!shutting)quit();}
};

