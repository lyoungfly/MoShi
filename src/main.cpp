#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <objidl.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <wtsapi32.h>
#include <cstdio>
#include <chrono>
#include <fcntl.h>
#include <io.h>
#include "renderer.hpp"
#include "desktop.hpp"
#include "panel.hpp"
#include "app.hpp"

void save(Bitmap& image,const wstring& name){
    CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
    if(image.Save(name.c_str(),&png,nullptr)!=Ok)throw std::runtime_error("PNG write failed");
}
void testSchedule(){
    for(int i=0;i<4;i++){
        int prev=(i+3)%4;
        assert(segment(switchAt[i])==i);assert(segment(switchAt[i]-1)==prev);
        assert(cycle(switchAt[i]).light[prev]==1);
        assert(cycle(switchAt[i]+15).light[i]==.5f);assert(cycle(switchAt[i]+30).light[i]==1);
        assert(cycle(fixedTime[i]).light[i]==1);
    }
    for(int s=0;s<86400;s++){
        Frame f=cycle(s/60.f);float a=0;
        for(float k:f.light){a+=k;assert(k>=0&&k<=1);}
        assert(fabsf(a-1)<1e-5);
    }
    assert(cycle(0).light[3]==1 && cycle(1439).light[3]==1);
}
void renderSamples(Renderer& engine,const wstring& path) {
    testSchedule();
    Target out;
    engine.create(out,2560,1440);
    for(int i=0;i<4;i++){
        auto bmp=engine.still(out,cycle(fixedTime[i]),.8f+i*2.107f);
        save(*bmp,path+L"\\"+std::to_wstring(i)+L".png");
    }
    Panel panel;panel.init(engine);
    State demo;demo.minute=1057;
    auto dusk=engine.still(out,cycle(1057),5.2f);
    Bitmap pane(panelW,panelH,PixelFormat32bppARGB);
    { Graphics gfx(&pane);panel.paint(gfx,demo,1,dusk.get()); }
    save(pane,path+L"\\panel.png");
    auto f=engine.still(out,cycle(1057),18.6f);save(*f,path+L"\\motion.png");
    FILE *log=_wfopen((path+L"\\result.txt").c_str(),L"w");
    if(log){fprintf(log,"86400 seconds tested. Texture %ux%u. Render %dx%d. D3D11: %s\n",engine.paperW,engine.paperH,out.w,out.h,engine.software?"WARP":"hardware");fclose(log);}
}
void film(Renderer& engine){
    _setmode(_fileno(stdout),_O_BINARY);
    constexpr int w=1920,h=1080,rate=30;
    std::vector<BYTE> frame(w*h*4);
    Target screen;engine.create(screen,w,h);
    for(int i=0;i<rate*24;i++){
        float t=i/float(rate);
        int k=int(t/6.f);
        Frame a=cycle(fixedTime[k]),b=cycle(fixedTime[(k+1)%4]);
        float u=fmodf(t,6);
        a.season[k]=smooth(u/6); b.season[(k+1)%4]=0.f;
        float q=smooth((u-4.2f)/1.8f);
        if(k==3)q=0;
        engine.draw(screen,mixFrame(a,b,q),t);
        engine.copy(screen,frame.data(),w*4);
        if(fwrite(frame.data(),1,frame.size(),stdout)!=frame.size())throw std::runtime_error("Video pipe closed");
    }
}
#include "gallery.hpp"
#include "music_test.hpp"
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    ULONG_PTR token; GdiplusStartupInput startup;
    GdiplusStartup(&token,&startup,nullptr);
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    int argc=0,rc=0; auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    wstring mode=argc>1?argv[1]:L"";
    try{
        if(mode.empty()||mode==L"--wallpaper"){
            if(auto existing=FindWindowW(mainClass,title)){
                PostMessageW(existing,showPanel,0,0);SetForegroundWindow(existing);
                LocalFree(argv);CoUninitialize();GdiplusShutdown(token);return 0;
            }
        }
        Renderer engine;
        engine.init();
        if(mode==L"--samples"&&argc==3)renderSamples(engine,argv[2]);
        else if(mode==L"--covers"&&argc==3)renderCovers(engine,argv[2]);
        else if(mode==L"--gallery"&&argc==3)renderGallery(engine,argv[2]);
        else if(mode==L"--tour")tour(engine);
        else if(mode==L"--film")film(engine);
        else if(mode==L"--verify"&&argc==3){
            expect(!legacyPlaying()&&!FindWindowW(mainClass,title),"Stop desktop playback before verifying.");
            verifyDesktop(engine,argv[2]);
        }
        else if(mode==L"--test-music"){
            App app(engine);app.init();MusicTest::run(app);
        }
        else if(mode==L"--test-ui"){
            testSchedule();
            App app(engine);app.init();
            checkCards(app);
            for(int i=0;i<4;i++){
                app.act(Button(Morning+i));
                assert(app.s.current()==i&&app.s.mode==i);
                engine.draw(app.preview,app.light(seconds()+3),float(i));
            }
            app.act(Auto);assert(app.s.mode==-1);
            app.act(Pause);assert(app.s.paused);
            app.act(Quiet);assert(!app.s.quiet);
            app.quit();
        }
        else {App app(engine);rc=app.run(mode==L"--wallpaper");}
    } catch(const std::exception& x) {
        if(mode==L"--samples"||mode==L"--film"||mode==L"--verify"||mode==L"--test-ui"||mode==L"--test-music"||mode==L"--covers"||mode==L"--gallery"||mode==L"--tour"){
            FILE *f=_wfopen(L"diagnostics.txt",L"w");
            if(f){fprintf(f,"%s\n",x.what());fclose(f);}
        }
        else MessageBoxA(nullptr,x.what(),"MoShi",MB_ICONERROR);
        rc=1;
    }
    LocalFree(argv);CoUninitialize();GdiplusShutdown(token);return rc;
}

