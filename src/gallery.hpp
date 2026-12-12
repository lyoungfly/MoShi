#pragma once
// Tools below render through the same device and draw path as the wallpaper.
// None of the gallery checks or exports creates an Explorer child.
inline void expect(bool v,const char* message){if(!v)throw std::runtime_error(message);}
inline void renderCovers(Renderer& r,const wstring& path){
    Bitmap strip(coverW,coverH*PaintingCount,PixelFormat32bppARGB);
    {
        Graphics g(&strip);
        Target sample;r.create(sample,coverW,coverH);
        for(int id=0;id<PaintingCount;id++){
            r.choose(id);
            auto paper=r.still(sample,cycle(fixedTime[poems[id].featured]),5.5f);
            g.DrawImage(paper.get(),0,id*coverH,coverW,coverH);
        }
    }
    save(strip,path);
}
inline void checkCards(App& app){
    auto& s=app.s;
    // Exercise the desktop draw loop without parenting any window to the
    // live shell. The two simulated monitors have different crop policies.
    Desktop simulated;
    for(auto dims: {SIZE{960,540},SIZE{720,540}}){
        auto display=std::make_unique<Wall>();
        display->hwnd=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,surfaceClass,L"",
            WS_POPUP,0,0,dims.cx,dims.cy,nullptr,nullptr,GetModuleHandle(nullptr),nullptr);
        expect(display->hwnd!=nullptr,"Hidden monitor creation failed");
        app.r.create(display->output,dims.cx,dims.cy,display->hwnd);
        simulated.displays.push_back(std::move(display));
    }
    app.act(Dusk);app.act(Pause);
    for(int i=0;i<PaintingCount;i++){
        auto z=cardBox(i);
        auto l=MAKELPARAM(app.pix(z.cx()),app.pix(z.cy()));
        expect(app.hit(l)==FirstCard+i,"Card hit testing");
        SendMessageW(app.window,WM_LBUTTONDOWN,MK_LBUTTON,l);
        SendMessageW(app.window,WM_LBUTTONUP,0,l);
        expect(s.painting==i&&app.r.current==i&&s.mode==2&&s.paused,"Manual selection or pause lost");
        app.r.draw(app.preview,app.light(seconds()),app.clock);
        expect(app.preview.fitted==i,"Old preview after switch");
        simulated.draw(app.r,app.light(seconds()),app.clock);
        for(auto& display:simulated.displays)
            expect(display->output.fitted==i,"Stale secondary display");
    }
    simulated.stop();
    app.key(VK_DOWN);expect(s.painting==Autumn,"Wrap forward");
    app.key(VK_UP);expect(s.painting==Buckwheat,"Wrap backward");
    app.act(Auto);app.act(Pause);app.key(VK_DOWN);
    expect(s.mode==-1&&!s.paused&&s.painting==Autumn,"Automatic mode lost");
    app.showFull(false);
    app.key(VK_DOWN);app.key('4');
    app.r.draw(app.wide,app.light(seconds()+2),3.f);
    expect(app.wide.fitted==Pass&&s.mode==3,"Fullscreen switch failed");
    app.closeFull(false);
    app.r.draw(app.preview,app.light(seconds()+2),3.f);
    expect(app.preview.fitted==Pass,"Preview retained previous scene after fullscreen");
    app.key(VK_UP);app.key('0');
    bool invalid=false;
    try{app.r.choose(PaintingCount);}catch(const std::out_of_range&){invalid=true;}
    expect(invalid&&app.r.current==Autumn,"Invalid painting changed the display");
}
inline void renderGallery(Renderer& r,const wstring& dir){
    testSchedule();
    using namespace Gdiplus;
    Panel panel;panel.init(r);
    const int sw=416,sh=234,dx=sw+12,dy=sh+13;
    Bitmap grid(210+4*dx,100+7*dy,PixelFormat32bppARGB);
    Target display,wide,narrow,uhd;
    r.create(display,2560,1440);r.create(wide,1008,432);r.create(narrow,720,540);
    r.create(uhd,3840,2160);
    std::string results="Time weights: 86400/86400. Pipeline: ";
    results+=r.software?"D3D11 WARP\n":"D3D11 hardware\n";
    results+=legacyPlaying()?"Original already playing: yes (untouched)\n":"Original already playing: no\n";
    {
        Graphics g(&grid);
        g.Clear(panel.paper);g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        panel.text(g,L"墨时 · 七景",{25,14,180,62},27,panel.ink,true,panel.serif);
        for(int i=0;i<4;i++){
            const int x=188+i*dx;
            panel.text(g,names[i],{x,12,sw,59},26,panel.ink,true,panel.serif,StringAlignmentCenter);
            panel.text(g,schedule[i],{x,53,sw,25},17,panel.muted,false,panel.digit,StringAlignmentCenter);
        }
        for(int id=0;id<PaintingCount;id++){
            double begin=seconds();r.choose(id);panel.times(r);
            int y=86+id*dy;
            wstring prefix=dir+L"\\"+std::to_wstring(id)+L"-";
            State s;s.painting=id;s.mode=poems[id].featured;s.minute=fixedTime[s.mode];
            panel.text(g,poems[id].card,{18,y+65,169,56},21,panel.ink,true,panel.serif,StringAlignmentCenter);
            panel.text(g,poems[id].poet,{18,y+115,169,37},16,panel.muted,false,nullptr,StringAlignmentCenter);
            double chooseMS=(seconds()-begin)*1000;
            for(int i=0;i<4;i++){
                Frame time=cycle(fixedTime[i]);
                auto shot=r.still(display,time,5.5f);
                save(*shot,prefix+std::to_wstring(i)+L".png");
                panel.image(g,*shot,{188+i*dx,y,sw,sh},7);
                if(i==s.mode){
                    Bitmap window(panelW,panelH,PixelFormat32bppARGB);
                    {Graphics gfx(&window);panel.paint(gfx,s,1,shot.get());}
                    save(window,prefix+L"panel.png");
                }
                // Sample identical and different playback instants into a reused
                // non-16:9 target. A frozen, corrupt or stale frame fails the run.
                std::vector<BYTE> init(wide.w*wide.h*4),later(init.size());
                auto read=[&](float t,std::vector<BYTE>& buf){r.draw(wide,time,t);r.copy(wide,buf.data(),wide.w*4);};
                read(5.5f,init);read(5.5f,later);
                expect(init==later,"Non-deterministic paused frame");
                read(7.25f,later);
                int changed=0,lit=0;
                for(size_t j=0;j<init.size();j+=4){
                    int diff=0;
                    for(int k=0;k<3;k++)diff+=abs(int(init[j+k])-int(later[j+k]));
                    changed+=diff>=6;lit+=int(init[j])+int(init[j+1])+int(init[j+2])>21;
                }
                expect(changed>200&&lit>wide.w*wide.h/2,"Blank or static output");
                results+="scene "+std::to_string(id)+" time "+std::to_string(i)+" pixels changed "
                    +std::to_string(changed)+"/"+std::to_string(wide.w*wide.h)+"\n";
            }
            auto sample=r.still(uhd,cycle(s.minute),5.5f);
            save(*sample,prefix+L"uhd.png");
            auto crop=r.still(narrow,cycle(s.minute),.67f);
            save(*crop,prefix+L"crop.png");
            if(id==Pass){
                float span=r.cropRatio(narrow.w,narrow.h);
                expect(.5f+span/2+r.frameShift(span,true)>1585.f/W,"Horses cropped");
            }
            if(id==Lotus){
                float span=1.f/r.cropRatio(wide.w,wide.h);
                expect(.5f-span/2+r.frameShift(span,false)<20.f/H,"Pond moon clipped");
            }
            auto panorama=r.still(wide,cycle(fixedTime[id==Lotus?3:s.mode]),.67f);
            save(*panorama,prefix+L"wide.png");
            expect(wide.fitted==id&&display.fitted==id&&narrow.fitted==id&&uhd.fitted==id,"Target stale");
            char line[148];
            snprintf(line,sizeof line,"Select + thumbs %.1f ms. Native 3840x2160. 16:9, 21:9 and 4:3 fit OK.\n",chooseMS);
            results+=line;
        }
    }
    save(grid,dir+L"\\gallery.png");
    r.choose(Autumn);r.draw(display,cycle(1057),2.47f);
    expect(display.fitted==Autumn,"Return to original failed");
    FILE* report=_wfopen((dir+L"\\result.txt").c_str(),L"wb");
    expect(report!=nullptr,"Cannot save report");
    fwrite(results.data(),1,results.size(),report);fclose(report);
}
inline void tour(Renderer& r){
    _setmode(_fileno(stdout),_O_BINARY);
    constexpr int w=1920,h=1080,rate=30;
    std::vector<BYTE> pixels(w*h*4);
    Target out;r.create(out,w,h);
    const int other[]={0,1,0,1,0,1,2};
    for(int id:{Pass,Snow,Prairie,Lotus,Wheat,Buckwheat,Autumn}){
        r.choose(id);
        for(int i=0;i<rate*7;i++){
            float t=i/float(rate);
            Frame from=cycle(fixedTime[other[id]]),to=cycle(fixedTime[poems[id].featured]);
            Frame light=mixFrame(from,to,smooth((t-1.68f)/1.85f));
            r.draw(out,light,t+1.86f);
            r.copy(out,pixels.data(),w*4);
            expect(fwrite(pixels.data(),1,pixels.size(),stdout)==pixels.size(),"Tour pipe closed");
        }
    }
}
