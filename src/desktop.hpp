#pragma once
#include "renderer.hpp"
const wchar_t surfaceClass[]=L"MoShi_Seven_Surface";
inline bool legacyPlaying(){
    // The original live wallpaper uses a named child. Its preview window
    // has an empty caption and is never a reason to block a new preview.
    for(const wchar_t* cls:{L"Progman",L"WorkerW"}){
        HWND host=nullptr;
        while((host=FindWindowExW(nullptr,host,cls,nullptr))){
            HWND old=FindWindowExW(host,nullptr,L"MoShi_Scroll_V1",L"墨时 · 秋思");
            if(old&&IsWindowVisible(old))return true;
            // The music edition can preview next to 1.3 / 1.4 without
            // attaching another layer behind the same desktop icons.
            HWND previous=FindWindowExW(host,nullptr,surfaceClass,L"墨时 · 诗画七景");
            if(previous&&IsWindowVisible(previous))return true;
        }
    }
    return false;
}
LRESULT CALLBACK SurfaceProc(HWND h,UINT m,WPARAM w,LPARAM l){
    if(m==WM_ERASEBKGND)return 1;
    if(m==WM_NCHITTEST)return HTTRANSPARENT;
    if(m==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
    if(m==WM_PAINT){PAINTSTRUCT p;BeginPaint(h,&p);EndPaint(h,&p);return 0;}
    return DefWindowProcW(h,m,w,l);
}
void registerSurface(){
    WNDCLASSW c{};c.lpfnWndProc=SurfaceProc;c.hInstance=GetModuleHandle(nullptr);
    c.lpszClassName=surfaceClass;c.hCursor=LoadCursor(nullptr,IDC_ARROW);
    if(!RegisterClassW(&c)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)throw std::runtime_error("Window class registration");
}
struct ShellLayout {
    HWND parent=nullptr,icons=nullptr,background=nullptr;
    bool raised=false;
    static BOOL CALLBACK visit(HWND top,LPARAM p){
        auto it=reinterpret_cast<ShellLayout*>(p);
        HWND icons=FindWindowExW(top,nullptr,L"SHELLDLL_DefView",nullptr);
        if(!icons)return TRUE;
        HWND behind=FindWindowExW(nullptr,top,L"WorkerW",nullptr);
        if(!behind)return TRUE;
        DWORD a=0,b=0;GetWindowThreadProcessId(top,&a);GetWindowThreadProcessId(behind,&b);
        if(a==b && IsWindowVisible(behind)){
            it->icons=icons;it->parent=behind;return FALSE;
        }
        return TRUE;
    }
    bool locate(){
        HWND prog=GetShellWindow();
        if(!prog)prog=FindWindowW(L"Progman",nullptr);
        if(!prog)return false;
        // A layered DefView is NOT evidence that the static background was split.
        // Request the split on both shell layouts, then use the resulting HWNDs.
        bool modern=(GetWindowLongPtrW(prog,GWL_EXSTYLE)&WS_EX_NOREDIRECTIONBITMAP)!=0;
        if(!modern || !FindWindowExW(prog,nullptr,L"WorkerW",nullptr)){
            DWORD_PTR ignored=0;
            for(LPARAM step:{0,1}){
                SendMessageTimeoutW(prog,0x052c,0x0d,step,
                    SMTO_ABORTIFHUNG|SMTO_NORMAL|SMTO_ERRORONEXIT,850,&ignored);
            }
        }
        for(int attempt=0;attempt<20;attempt++){
            HWND view=FindWindowExW(prog,nullptr,L"SHELLDLL_DefView",nullptr);
            if(view && (GetWindowLongPtrW(prog,GWL_EXSTYLE)&WS_EX_NOREDIRECTIONBITMAP)){
                HWND bg=FindWindowExW(prog,nullptr,L"WorkerW",nullptr);
                if(bg && IsWindowVisible(bg)){
                    parent=prog;icons=view;background=bg;raised=true;
                    return true;
                }
            }else{
                // Legacy desktops have a sibling WorkerW behind the icon host.
                EnumWindows(visit,(LPARAM)this);
                if(parent && icons)return true;
            }
            Sleep(15);
        }
        if(modern)throw std::runtime_error("No separate WorkerW under the desktop icons");
        return false;
    }
};
struct Wall {
    Target output;HWND hwnd=nullptr;RECT r{};
    void start(Renderer& eng,const ShellLayout& shell,RECT area){
        r=area;
        POINT at{r.left,r.top};MapWindowPoints(nullptr,shell.parent,&at,1);
        int width=r.right-r.left,height=r.bottom-r.top;
        DWORD flags=WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_TRANSPARENT;
        if(shell.raised)flags|=WS_EX_LAYERED;
        hwnd=CreateWindowExW(flags,surfaceClass,L"墨时 · 诗画七景",WS_POPUP|WS_CLIPSIBLINGS,
            0,0,width,height,nullptr,nullptr,GetModuleHandle(nullptr),nullptr);
        if(!hwnd){DWORD code=GetLastError();throw std::runtime_error("Create wallpaper window: "+std::to_string(code));}
        SetWindowLongPtrW(hwnd,GWL_STYLE,WS_CHILD|WS_CLIPSIBLINGS);
        SetLastError(0);
        SetParent(hwnd,shell.parent);
        DWORD code=GetLastError();
        if(GetParent(hwnd)!=shell.parent)throw std::runtime_error("Explorer parent: "+std::to_string(code));
        if(shell.raised && !SetLayeredWindowAttributes(hwnd,0,255,LWA_ALPHA))
            throw std::runtime_error("Could not prepare the wallpaper layer");
        float scale=eng.software?std::min(1.f,1280.f/width):1.f;
        eng.create(output,int(width*scale),int(height*scale),hwnd);
        if(!SetWindowPos(hwnd,shell.raised?shell.icons:HWND_BOTTOM,at.x,at.y,width,height,SWP_NOACTIVATE|SWP_SHOWWINDOW))
            throw std::runtime_error("Could not place wallpaper below icons");
    }
    void close(){
        output.reset();
        if(hwnd&&IsWindow(hwnd))DestroyWindow(hwnd);
        hwnd=nullptr;
    }
    ~Wall(){close();}
};
struct Desktop {
    ShellLayout shell;
    std::vector<unique_ptr<Wall>> displays;
    static BOOL CALLBACK monitor(HMONITOR,HDC,LPRECT area,LPARAM p){
        auto list=reinterpret_cast<std::vector<RECT>*>(p);
        for(auto r:*list)if(EqualRect(&r,area))return TRUE;
        list->push_back(*area);return TRUE;
    }
    bool on()const{return !displays.empty();}
    void start(Renderer& eng){
        stop();
        if(!shell.locate())throw std::runtime_error("Explorer desktop is unavailable");
        std::vector<RECT> monitors;
        EnumDisplayMonitors(nullptr,nullptr,monitor,(LPARAM)&monitors);
        if(monitors.empty())throw std::runtime_error("No display");
        try{
            for(auto r:monitors){
                auto wall=std::make_unique<Wall>();wall->start(eng,shell,r);
                displays.push_back(std::move(wall));
            }
        }catch(...){stop();throw;}
    }
    bool healthy(){
        if(!on()||!IsWindow(shell.parent)||!IsWindow(shell.icons))return false;
        if(shell.raised && (GetParent(shell.icons)!=shell.parent ||
            !IsWindowVisible(shell.background)||GetParent(shell.background)!=shell.parent||
            FindWindowExW(shell.parent,nullptr,L"WorkerW",nullptr)!=shell.background))return false;
        for(auto& out:displays){
            HWND h=out->hwnd;
            if(!IsWindowVisible(h)||GetParent(h)!=shell.parent)return false;
            RECT actual{};
            if(!GetWindowRect(h,&actual)||!EqualRect(&actual,&out->r))return false;
            if(shell.raised){
                auto ordered=[&](){
                    int stage=0;
                    for(HWND w=GetWindow(shell.parent,GW_CHILD);w;w=GetWindow(w,GW_HWNDNEXT)){
                        if(w==shell.icons)stage=1;
                        if(w==h){if(stage!=1)return false;stage=2;}
                        if(w==shell.background)return stage==2;
                    }
                    return false;
                };
                if(!ordered()){
                    if(!SetWindowPos(h,shell.icons,0,0,0,0,SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE) || !ordered())
                        return false;
                }
                BYTE opacity=0;DWORD bits=0;
                if(!GetLayeredWindowAttributes(h,nullptr,&opacity,&bits)||!(bits&LWA_ALPHA)||opacity!=255)
                    return false;
            }
        }
        return true;
    }
    void draw(Renderer& eng,Frame f,float t,bool showPoem){
        for(auto& out:displays)eng.draw(out->output,f,t,showPoem);
    }
    void stop(){
        HWND parent=shell.parent;
        displays.clear();shell=ShellLayout();
        if(IsWindow(parent))InvalidateRect(parent,nullptr,TRUE);
    }
    ~Desktop(){stop();}
};
inline bool otherFullscreen(HWND panel){
    HWND h=GetForegroundWindow();
    if(!h||h==panel||h==GetShellWindow()||IsIconic(h)||!IsWindowVisible(h))return false;
    DWORD pid=0;GetWindowThreadProcessId(h,&pid);
    if(pid==GetCurrentProcessId())return false;
    wchar_t cls[80]{};GetClassNameW(h,cls,80);
    if(!wcscmp(cls,L"Progman")||!wcscmp(cls,L"WorkerW")||!wcscmp(cls,L"Shell_TrayWnd"))return false;
    RECT r{};if(FAILED(DwmGetWindowAttribute(h,DWMWA_EXTENDED_FRAME_BOUNDS,&r,sizeof r)))GetWindowRect(h,&r);
    MONITORINFO mi={sizeof(mi)};
    if(!GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&mi))return false;
    auto m=mi.rcMonitor;
    return r.left<=m.left+1&&r.top<=m.top+1&&r.right>=m.right-1&&r.bottom>=m.bottom-1;
}
void verifyDesktop(Renderer& eng,const wstring& path){
    registerSurface();
    Desktop desktop;desktop.start(eng);
    bool attached=desktop.healthy();
    HWND view=desktop.displays.front()->hwnd;
    auto& monitor=*desktop.displays.front();
    RECT r;GetWindowRect(view,&r);
    bool size=EqualRect(&r,&monitor.r),visible=IsWindowVisible(view),raised=desktop.shell.raised;
    DWORD style=(DWORD)GetWindowLongPtrW(view,GWL_EXSTYLE);
    int screens=(int)desktop.displays.size();int frames=0;
    ULONGLONG first=GetTickCount64();
    while(GetTickCount64()-first<1500){
        MSG msg;
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
        desktop.draw(eng,cycle(1057),float(frames)/30.f,false);
        ++frames;Sleep(31);
    }
    attached=attached&&desktop.healthy();
    desktop.stop();
    FILE *f=_wfopen(path.c_str(),L"w");
    if(f){fprintf(f,"monitors=%d raised=%d attachedBelowIcons=%d visible=%d bounds=%ld,%ld,%ld,%ld exact=%d transparent=%d frames=%d detached=%d\n",screens,raised,attached,visible,r.left,r.top,r.right,r.bottom,size,!!(style&WS_EX_TRANSPARENT),frames,!IsWindow(view));fclose(f);}
    if(!attached||!size||!visible||IsWindow(view))throw std::runtime_error("Desktop self-test");
}

