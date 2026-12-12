#pragma once
#include "renderer.hpp"
enum Button { None,Min,Close,Auto,Morning,Noon,Dusk,Night,Pause,Full,Fps,Quiet,ShowPoem,Sound,Volume,Apply,Hide,Quit,FirstCard,LastCard=FirstCard+PaintingCount-1 };
struct Box {
    int x,y,w,h;
    bool hit(int a,int b) const{return a>=x&&a<x+w&&b>=y&&b<y+h;}
    int cx()const{return x+w/2;}
    int cy()const{return y+h/2;}
};
constexpr Box previewArea={32,84,736,414};
constexpr int panelW=1112,panelH=826;
constexpr Box cardBox(int i){
    return {32+i*148+(i>=Pass?12:0)+(i>=Lotus?12:0),630,136,104};
}
constexpr Box zone[]={
    {0,0,0,0},{1004,13,40,40},{1052,13,40,40},{802,92,269,49},
    {800,159,280,77},{800,246,280,77},{800,333,280,77},{800,420,280,77},
    {668,519,43,42},{724,519,44,42},{87,763,112,42},{236,763,197,42},
    {490,515,164,38},{333,15,92,42},{609,15,171,42},{863,760,217,47},{695,760,147,47}
};
constexpr int volumeLeft=624,volumeRight=722;
struct State {
    int mode=-1, rate=2, painting=Autumn;
    float minute=700;
    bool active=false,paused=false,quiet=true,sleeping=false;
    bool musicEnabled=true,previewSilent=false,audioUnavailable=false;
    int volume=30;
    bool musicOn()const{return musicEnabled&&!previewSilent;}
    std::array<bool,PaintingCount> showPoem{};
    bool inscribed()const{return showPoem[painting];}
    Button hover=None,pressed=None;
    int current()const{return mode<0?segment(minute):mode;}
};
struct Panel {
    unique_ptr<Bitmap> thumb[4];
    unique_ptr<Bitmap> cover[PaintingCount];
    unique_ptr<Bitmap> icon;
    const Color ink=Color(25,51,53),muted=Color(91,109,106),vermilion=Color(165,72,48);
    const Color paper=Color(248,247,241),line=Color(218,222,213),fade=Color(233,237,229);
    const wchar_t *sans=L"Microsoft YaHei UI",*serif=L"SimSun",*digit=L"Segoe UI";
    void times(Renderer& r){
        Target out;r.create(out,320,180);
        unique_ptr<Bitmap> batch[4];
        for(int i=0;i<4;i++)batch[i]=r.still(out,cycle(fixedTime[i]),i*1.8f);
        for(int i=0;i<4;i++)thumb[i]=std::move(batch[i]);
    }
    void init(Renderer& r){
        times(r);
        Resource streamData(30);ComPtr<IStream> stream;
        stream.Attach(SHCreateMemStream((const BYTE*)streamData.data,streamData.bytes));
        Bitmap strip(stream.Get(),FALSE);
        if(strip.GetWidth()!=coverW||strip.GetHeight()!=coverH*PaintingCount)
            throw std::runtime_error("Invalid gallery strip");
        for(int i=0;i<PaintingCount;i++){
            cover[i].reset(strip.Clone(0,i*coverH,coverW,coverH,PixelFormat32bppPARGB));
            if(!cover[i]||cover[i]->GetLastStatus()!=Ok)throw std::runtime_error("Gallery card");
        }
        HICON ic=(HICON)LoadImageW(GetModuleHandle(nullptr),MAKEINTRESOURCEW(1),IMAGE_ICON,128,128,LR_DEFAULTCOLOR);
        icon.reset(Bitmap::FromHICON(ic));DestroyIcon(ic);
        for(auto face:{L"方正清刻本悦宋简体",L"STZhongsong",L"Microsoft YaHei UI"}){
            FontFamily fam(face);if(fam.IsAvailable()){serif=face;break;}
        }
    }
    static void round(GraphicsPath& p,Box b,float r){
        float d=r*2;
        p.AddArc((float)b.x,(float)b.y,d,d,180,90);
        p.AddArc(b.x+b.w-d,(float)b.y,d,d,270,90);
        p.AddArc(b.x+b.w-d,b.y+b.h-d,d,d,0,90);
        p.AddArc((float)b.x,b.y+b.h-d,d,d,90,90);
        p.CloseFigure();
    }
    void text(Graphics& g,const wstring& s,Box area,int px,Color c,bool bold=false,const wchar_t *face=nullptr,StringAlignment align=StringAlignmentNear){
        Font font(face?face:sans,(REAL)px,bold?FontStyleBold:FontStyleRegular,UnitPixel);
        StringFormat fmt;
        fmt.SetLineAlignment(StringAlignmentCenter);fmt.SetAlignment(align);
        fmt.SetFormatFlags(StringFormatFlagsNoWrap|StringFormatFlagsNoClip);
        SolidBrush brush(c);
        g.DrawString(s.c_str(),-1,&font,RectF((REAL)area.x,(REAL)area.y,(REAL)area.w,(REAL)area.h),&fmt,&brush);
    }
    void rect(Graphics& g,Box b,Color fill,int radius=9,Color edge=Color(0,0,0,0)){
        GraphicsPath path;round(path,b,(float)radius);
        SolidBrush bg(fill);g.FillPath(&bg,&path);
        if(edge.GetA()){Pen p(edge,1.15f);g.DrawPath(&p,&path);}
    }
    void circle(Graphics& g,int x,int y,int radius,Color c){
        SolidBrush brush(c);g.FillEllipse(&brush,x-radius,y-radius,radius*2,radius*2);
    }
    void image(Graphics& g,Bitmap& bmp,Box b,int radius){
        auto mark=g.Save();GraphicsPath path;round(path,b,(float)radius);
        g.SetClip(&path);
        g.DrawImage(&bmp,b.x,b.y,b.w,b.h);
        g.Restore(mark);
    }
    void rule(Graphics& g,int x,int y,int x1,int y1,Color c,float width=1){
        Pen pen(c,width);pen.SetStartCap(LineCapRound);pen.SetEndCap(LineCapRound);
        g.DrawLine(&pen,x,y,x1,y1);
    }
    void toggle(Graphics& g,int x,int y,bool on,bool over){
        auto bg=on?(over?Color(52,106,92):Color(39,89,79)):(over?Color(162,174,166):Color(186,195,186));
        rect(g,{x,y,42,24},bg,12);circle(g,x+(on?30:12),y+12,9,Color::White);
    }
    void musicBar(Graphics& g,const State& st){
        const Color pine(32,85,73);
        const bool on=st.musicOn(),warn=st.audioUnavailable&&on;
        const Color c=warn?vermilion:on?pine:muted;
        rect(g,{333,15,447,42},Color(240,242,234),20,line);
        if(st.hover==Sound||st.pressed==Sound)rect(g,{337,18,84,36},Color(222,232,222),17);
        const int x=360,y=36;
        Point horn[]={{x-11,y-4},{x-6,y-4},{x,y-9},{x,y+9},{x-6,y+4},{x-11,y+4}};
        SolidBrush speaker(c);g.FillPolygon(&speaker,horn,6);
        if(on&&!warn){
            Pen sound(c,1.65f);
            g.DrawArc(&sound,x-5,y-5,10,10,-52,104);g.DrawArc(&sound,x-9,y-9,18,18,-49,98);
        }else{
            rule(g,x+4,y-3,x+10,y+3,c,1.6f);rule(g,x+4,y+3,x+10,y-3,c,1.6f);
        }
        text(g,on?L"配乐":L"静音",{377,15,44,42},15,c,true);
        rule(g,424,26,424,46,Color(205,214,204));
        const auto& track=songs[st.painting];
        text(g,track.title,{438,14,80,43},17,ink,true,serif);
        text(g,warn?L"音频不可用":track.timbre,{519,15,95,42},14,warn?vermilion:muted);
        const int v=on?st.volume:0;
        const int knob=volumeLeft+int(std::lround((volumeRight-volumeLeft)*v*.01f));
        rule(g,volumeLeft,y,volumeRight,y,Color(197,208,197),4);
        if(v>0)rule(g,volumeLeft,y,knob,y,c,4);
        circle(g,knob,y,st.hover==Volume||st.pressed==Volume?8:6,c);
        circle(g,knob,y,2,Color::White);
        text(g,std::to_wstring(v)+L"%",{730,15,44,42},14,c,false,digit,StringAlignmentCenter);
    }
    void paint(Graphics& g,const State& st,float scale,Bitmap *still=nullptr){
        g.Clear(paper);g.SetSmoothingMode(SmoothingModeAntiAlias);g.SetPixelOffsetMode(PixelOffsetModeHighQuality);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        g.ScaleTransform(scale,scale);
        auto over=[&](int id){return st.hover==id;};
        auto center=[&](const wstring& label,Box area,int px,Color c,bool bold=false){
            text(g,label,area,px,c,bold,nullptr,StringAlignmentCenter);};
        image(g,*icon,{30,16,42,42},10);
        text(g,L"墨 时",{81,11,91,51},27,ink,true,serif);
        rule(g,167,26,167,47,line);
        text(g,L"诗画七景",{184,17,129,39},16,muted);
        musicBar(g,st);
        wchar_t clock[24];swprintf(clock,24,L"%02d:%02d",int(st.minute)/60,int(st.minute)%60);
        text(g,L"本地时间",{836,17,78,36},14,muted);
        text(g,clock,{911,15,68,38},18,ink,true,digit);
        rule(g,987,25,987,45,line);
        for(auto id:{Min,Close}){
            auto z=zone[id];
            if(over(id))rect(g,z,id==Close?Color(244,220,209):fade);
            int x=z.cx(),y=z.cy()+1;
            if(id==Min)rule(g,x-6,y,x+6,y,muted,1.7f);
            else {rule(g,x-5,y-5,x+5,y+5,muted,1.65f);rule(g,x+5,y-5,x-5,y+5,muted,1.65f);}
        }
        if(still)image(g,*still,previewArea,14);
        text(g,L"随本地时间切换",{800,88,188,53},18,ink,true);
        toggle(g,1036,103,st.mode<0,over(Auto));
        rule(g,801,144,1078,144,line);
        for(int i=0;i<4;i++){
            auto id=Morning+i;Box z=zone[id];bool current=i==st.current();
            Color focus=st.mode<0?Color(65,110,92):vermilion;
            Color bg=current?(st.mode<0?Color(229,237,228):Color(247,234,219)):over(id)?fade:paper;
            rect(g,z,bg,11,current?focus:line);
            image(g,*thumb[i],{z.x+10,z.y+11,98,55},6);
            text(g,names[i],{z.x+119,z.y+9,120,30},17,current?focus:ink,true);
            text(g,schedule[i],{z.x+120,z.y+37,137,29},14,muted,false,digit);
            int x=z.x+254,y=z.cy();
            Pen pen(current?focus:Color(172,186,175),1.4f);g.DrawEllipse(&pen,x-8,y-8,16,16);
            if(current)circle(g,x,y,5,focus);
        }
        const auto& poem=poems[st.painting];
        text(g,poem.title,{29,508,288,49},28,ink,true,serif);
        text(g,poem.credit(),{53+int(wcslen(poem.title))*30,517,175,31},15,muted);
        text(g,poem.verse,{31,550,730,34},st.painting==Autumn?16:18,muted,false,serif);
        const Box check=zone[ShowPoem];
        if(over(ShowPoem))rect(g,check,fade);
        const int x=check.x+19,y=check.cy();
        const Color pine(32,82,74);
        rect(g,{x-9,y-9,18,18},st.inscribed()?pine:paper,4,st.inscribed()||over(ShowPoem)?pine:muted);
        if(st.inscribed()){
            rule(g,x-5,y,x-1,y+4,Color::White,2);
            rule(g,x-1,y+4,x+5,y-4,Color::White,2);
        }
        text(g,L"显示诗句与作者",{x+16,check.y,138,check.h},16,st.inscribed()?pine:ink);
        for(auto id:{Pause,Full}){
            Box z=zone[id];rect(g,z,over(id)?fade:paper,10,line);
            int x=z.cx(),y=z.cy();
            if(id==Pause){
                if(st.paused){
                    Point tri[]={{x-5,y-8},{x+8,y},{x-5,y+8}};SolidBrush color(ink);g.FillPolygon(&color,tri,3);
                }else{
                    rule(g,x-4,y-7,x-4,y+7,ink,3);rule(g,x+4,y-7,x+4,y+7,ink,3);
                }
            }else{
                for(int a:{-1,1})for(int b:{-1,1}){
                    rule(g,x+8*a,y+8*b,x+3*a,y+8*b,ink,1.8f);
                    rule(g,x+8*a,y+8*b,x+8*a,y+3*b,ink,1.8f);
                }
            }
        }
        wstring status=st.paused?L"已暂停":(st.sleeping?L"全屏暂停中":st.active?L"桌面播放中":L"预览中");
        status+=L"  ·  ";status+=st.mode<0?L"自动":L"固定";status+=L" · ";status+=names[st.current()];
        circle(g,809,534,4,st.paused||st.sleeping?vermilion:Color(64,131,99));
        text(g,status,{821,516,265,36},15,ink);
        text(g,st.mode<0?L"点击时段可固定画面":L"开启自动切换即可恢复随时间变化",{799,553,292,32},14,muted);
        auto group=[&](int first,int last,const wchar_t* caption,int width){
            int x=cardBox(first).x;
            text(g,caption,{x-2,593,width,28},14,muted,true);
            rule(g,x+width+4,608,cardBox(last).x+136,608,line);
        };
        group(Autumn,Autumn,L"马致远 · 元曲",100);
        group(Pass,Prairie,L"王维 · 边塞",88);
        group(Lotus,Buckwheat,L"白居易 · 田园",100);
        for(int i=0;i<PaintingCount;i++){
            Box z=cardBox(i);
            bool on=st.painting==i;
            if(on||over(FirstCard+i))
                rect(g,{z.x-4,z.y-4,z.w+8,z.h+6},on?pine:fade,10);
            image(g,*cover[i],{z.x,z.y,z.w,76},7);
            text(g,poems[i].card,{z.x,z.y+76,z.w,28},14,on?Color(255,253,240):ink,on,nullptr,StringAlignmentCenter);
        }
        rule(g,32,747,1080,747,line);
        text(g,L"帧率",{31,761,55,43},16,ink);
        rect(g,zone[Fps],over(Fps)?fade:paper,9,line);
        text(g,std::to_wstring(fpsList[st.rate])+L" FPS",{99,763,79,41},16,ink,true,digit);
        rule(g,174,781,179,786,muted,1.6f);rule(g,179,786,184,781,muted,1.6f);
        rule(g,218,771,218,797,line);
        toggle(g,240,772,st.quiet,over(Quiet));text(g,L"全屏时自动暂停",{290,762,160,43},15,ink);
        if(!st.active)text(g,L"↑ ↓  切换画作      ← →  切换时段",{471,762,355,43},14,muted);
        if(st.active){
            rect(g,zone[Hide],over(Hide)?fade:paper,10,line);
            center(L"收至托盘",zone[Hide],16,ink);
        }
        rect(g,zone[Apply],st.active?(over(Apply)?Color(137,56,35):vermilion):(over(Apply)?Color(52,101,89):Color(30,72,67)),11);
        center(st.active?L"停止桌面播放":L"应用到桌面",zone[Apply],17,Color::White,true);
    }
};

