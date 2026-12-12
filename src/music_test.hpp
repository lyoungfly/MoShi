#pragma once
// Offline UI tests still run without a sound card. This additional test needs
// a working default endpoint. Its private XAudio2 output is always silent.
struct MusicTest {
    static UINT64 played(IXAudio2SourceVoice* v){
        XAUDIO2_VOICE_STATE st{};
        v->GetState(&st);
        expect(st.BuffersQueued==1,"Missing music loop");
        return st.SamplesPlayed;
    }
    static void waitFor(IXAudio2SourceVoice* v,UINT64 threshold){
        for(int i=0;i<70;i++){
            if(played(v)>threshold)return;
            Sleep(12);
        }
        throw std::runtime_error("Audio cursor did not advance");
    }
    static void cursorStopped(IXAudio2SourceVoice* v){
        Sleep(65);auto before=played(v);Sleep(80);
        expect(played(v)==before,"Pause lost position");
    }
    static void run(App& a){
        auto& m=a.music;auto& s=a.s;
        auto click=[&](Button id,int x){
            auto l=MAKELPARAM(a.pix(x),a.pix(zone[id].cy()));
            expect(a.hit(l)==id,"Music control hit test");
            SendMessageW(a.window,WM_LBUTTONDOWN,MK_LBUTTON,l);
            SendMessageW(a.window,WM_LBUTTONUP,0,l);
        };
        expect(s.musicOn()&&s.volume==30,"Initial volume");
        click(Sound,zone[Sound].cx());expect(!s.musicOn(),"Mute button");
        a.key('M');expect(s.musicOn()&&s.volume==30,"Keyboard mute");
        click(Volume,volumeLeft);expect(!s.musicOn(),"Slider mute");
        click(Volume,(volumeLeft+volumeRight)/2);expect(s.musicOn()&&std::abs(s.volume-50)<=2,"Slider midpoint");
        click(Volume,volumeRight);expect(s.volume>=98,"Slider maximum");
        a.key(VK_OEM_PLUS);a.key(VK_OEM_MINUS);expect(s.volume==95,"Volume keys");
        // Leave music enabled for transport testing, but route it to zero gain.
        s.volume=0;
        a.showFull(false);
        auto parts=[&](){
            int n=0;for(auto& p:m.parts)n+=p.voice!=nullptr;return n;
        };
        auto gain=[&](int i){
            float g=-1;expect(m.parts[i].voice!=nullptr,"Missing source");
            m.parts[i].voice->GetVolume(&g);return g;
        };
        double t=0;
        auto pump=[&](double dt){
            t+=dt;a.syncAudio(t);
            expect(!s.audioUnavailable,"No audio endpoint or invalid resource");
            if(m.output){float g=-1;m.output->GetVolume(&g);expect(g==0.f,"Test must be silent");}
        };
        pump(0);pump(.5);
        expect(parts()==1&&m.target==Autumn&&gain(Autumn)>.99f,"Initial track");
        for(int id=0;id<PaintingCount;id++){
            a.changePainting(id);pump(.05);pump(.7);
            if(id>0){
                expect(parts()==2&&gain(id)>.5f&&gain(id-1)>.5f,"Two-way crossfade");
            }
            pump(.9);
            expect(m.target==id&&parts()==1&&gain(id)>.99f,"Previous track not released");
            auto voice=m.parts[id].voice;
            waitFor(voice,1600);
            auto pos=played(voice);
            a.key('4');a.key('P');a.key('1');a.key('P');pump(.04);
            expect(voice==m.parts[id].voice&&played(voice)>=pos,"Time or inscription restarted audio");
            // Cross the actual last ADPCM block and repeat from the first.
            MusicClip clip(id);
            expect(clip.frames>48000*90&&clip.frames<48000*160,"Unexpected duration");
            IXAudio2SourceVoice* tail=nullptr;
            check(m.engine->CreateSourceVoice(&tail,&clip.format.wfx,0,1.f),"Loop test");
            clip.buffer.PlayBegin=clip.frames-256*8;
            clip.buffer.PlayLength=256*8;
            check(tail->SubmitSourceBuffer(&clip.buffer),"Wrap buffer");
            check(tail->Start(),"Wrap playback");
            waitFor(tail,4608);
            tail->DestroyVoice();
        }
        auto v=m.parts[Buckwheat].voice;
        a.key(VK_SPACE);pump(.1);cursorStopped(v);
        auto cursor=played(v);
        a.key(VK_SPACE);pump(.1);pump(.5);waitFor(v,cursor+40);
        s.sleeping=true;pump(.1);cursorStopped(v);
        s.sleeping=false;pump(.1);pump(.5);
        a.message(a.window,WM_WTSSESSION_CHANGE,WTS_SESSION_LOCK,0);cursorStopped(v);
        a.message(a.window,WM_WTSSESSION_CHANGE,WTS_SESSION_UNLOCK,0);pump(.01);pump(.5);
        a.key('M');pump(.05);cursorStopped(v);
        a.key(VK_UP);pump(.08);expect(parts()==0,"Muted change kept old track");
        a.key('M');pump(.1);pump(.5);
        for(int id:{Autumn,Wheat,Pass,Snow,Lotus,Pass,Autumn,Prairie}){
            a.changePainting(id);pump(.047);
            float sum=0;for(auto& p:m.parts)sum+=p.level*p.level;
            expect(std::abs(sum-1)<.002f,"Crossfade gain drift");
        }
        pump(1.6);expect(parts()==1&&m.target==Prairie,"Rapid switching leaked tracks");
        a.key(VK_SPACE);pump(.05);a.changePainting(Lotus);pump(.04);
        expect(parts()==0,"Paused change started playback");
        a.key(VK_SPACE);pump(.05);pump(.42);expect(m.target==Lotus&&parts()==1,"Paused selection");
        a.closeFull(false);pump(.01);expect(m.held,"Hidden preview still playing");
        a.wall.displays.push_back(std::make_unique<Wall>());
        a.wall.displays.push_back(std::make_unique<Wall>());
        s.active=true;pump(.01);pump(.5);
        expect(!m.held&&parts()==1,"Tray or multi-monitor audio routing");
        m.OnCriticalError(E_FAIL);pump(.04);pump(.5);
        expect(parts()==1&&m.target==Lotus,"Device recovery");
        bool invalid=m.follow(-1,true,0,t);
        expect(!invalid&&!m.engine&&parts()==0,"Missing resource should fail quietly");
        expect(!m.follow(Lotus,true,0,t+1),"Failure backoff");
        pump(3.2);pump(.45);expect(parts()==1,"Audio retry");
        a.detach();pump(.2);
        expect(!m.engine&&!parts()&&!s.musicOn()&&s.musicEnabled,"Stop did not silence preview");
        a.quit();
    }
};
