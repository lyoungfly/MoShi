#pragma once
// One XAudio2 graph per app. Every voice reads directly from an embedded RIFF
// resource. No file extraction, audio worker in the render loop or per-screen voices.
#include "renderer.hpp"
#include <mmreg.h>
#include <xaudio2.h>
#include <atomic>
#include <cstring>

struct MusicClip {
    // ADPCMWAVEFORMAT ends in a variable-size coefficient array.
    struct Format {
        WAVEFORMATEX wfx;
        WORD wSamplesPerBlock,wNumCoef;
        ADPCMCOEFSET pairs[7];
    } format{};
    static_assert(sizeof(Format)==50);
    XAUDIO2_BUFFER buffer{};
    UINT32 frames=0;
    explicit MusicClip(int id) {
        if(id<0||id>=PaintingCount)throw std::out_of_range("Music index");
        Resource source(100+poems[id].resource);
        const auto* data=static_cast<const BYTE*>(source.data);
        auto require=[](bool valid){if(!valid)throw std::runtime_error("Invalid music resource");};
        auto u32=[](const BYTE* p){DWORD v;std::memcpy(&v,p,4);return v;};
        require(source.bytes>=12&&!std::memcmp(data,"RIFF",4)&&!std::memcmp(data+8,"WAVE",4));
        require(u32(data+4)==source.bytes-8);
        const size_t end=source.bytes;
        for(size_t i=12;i+8<=end;){
            const size_t bytes=u32(data+i+4);
            const BYTE *p=data+i+8;
            require(bytes<=end-i-8);
            if(!std::memcmp(data+i,"fmt ",4)){
                require(bytes==sizeof(format));
                std::memcpy(&format,p,sizeof(format));
            }else if(!std::memcmp(data+i,"fact",4)){
                require(bytes>=4);frames=u32(p);
            }else if(!std::memcmp(data+i,"data",4)){
                buffer.AudioBytes=UINT32(bytes);buffer.pAudioData=p;
            }
            i+=8+bytes+(bytes&1);
        }
        const auto& f=format.wfx;
        require(f.wFormatTag==WAVE_FORMAT_ADPCM&&f.nChannels==2&&f.nSamplesPerSec==48000&&
                f.nBlockAlign==268&&f.wBitsPerSample==4&&f.cbSize==32&&f.nAvgBytesPerSec==50250&&
                format.wSamplesPerBlock==256&&format.wNumCoef==7);
        require(buffer.pAudioData&&buffer.AudioBytes&&buffer.AudioBytes%f.nBlockAlign==0&&
                frames==buffer.AudioBytes/f.nBlockAlign*format.wSamplesPerBlock);
        buffer.LoopCount=XAUDIO2_LOOP_INFINITE;
        buffer.LoopLength=buffer.PlayLength=frames;
    }
};

class MusicPlayer final: public IXAudio2EngineCallback {
    struct Part {
        IXAudio2SourceVoice* voice=nullptr;
        float level=0,from=0;
        void clear(){
            if(voice)voice->DestroyVoice();
            voice=nullptr;level=from=0;
        }
    };
    std::array<Part,PaintingCount> parts{};
    HMODULE library=nullptr;
    IXAudio2* engine=nullptr;
    IXAudio2MasteringVoice* output=nullptr;
    bool registered=false,held=true;
    int target=-1,applied=-1;
    double begin=0,length=0,retryAt=0;
    std::atomic<bool> lost{false};
    void STDMETHODCALLTYPE OnProcessingPassStart() override {}
    void STDMETHODCALLTYPE OnProcessingPassEnd() override {}
    void STDMETHODCALLTYPE OnCriticalError(HRESULT) override {lost.store(true);}
    void open(){
        library=LoadLibraryExW(L"xaudio2_9.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!library)throw std::runtime_error("XAudio2 unavailable");
        auto proc=GetProcAddress(library,"XAudio2Create");
        if(!proc)throw std::runtime_error("XAudio2Create unavailable");
        decltype(&XAudio2Create) create=nullptr;
        static_assert(sizeof(create)==sizeof(proc));
        std::memcpy(&create,&proc,sizeof(proc));
        check(create(&engine,0,XAUDIO2_DEFAULT_PROCESSOR),"XAudio2Create");
        check(engine->RegisterForCallbacks(this),"Audio callbacks");
        registered=true;
        check(engine->CreateMasteringVoice(&output,0,0,0,nullptr,nullptr,AudioCategory_Media),"Default audio output");
    }
    void load(int id){
        MusicClip clip(id);
        auto& p=parts[id];
        check(engine->CreateSourceVoice(&p.voice,&clip.format.wfx,0,1.f),"Music voice");
        check(p.voice->SetVolume(0.f),"Initial gain");
        check(p.voice->SubmitSourceBuffer(&clip.buffer),"Music loop");
        check(p.voice->Start(),"Music start");
    }
    void updateGain(double now){
        if(length<=0)return;
        float t=std::clamp(float((now-begin)/length),0.f,1.f);
        float a=std::cos(t*pi*.5f),b=std::sin(t*pi*.5f);
        // Interpolate power. A third click during a fade starts from the actual
        // audible mix, even when the destination is still fading out.
        for(int i=0;i<PaintingCount;i++){
            auto& p=parts[i];if(!p.voice)continue;
            if(t>=1&&i!=target){p.clear();continue;}
            p.level=std::hypot(a*p.from,i==target?b:0.f);
            check(p.voice->SetVolume(p.level),"Music fade");
        }
        if(t>=1)length=0;
    }
    void hold(int id){
        if(held&&target==id)return;
        for(int i=0;i<PaintingCount;i++){
            auto& p=parts[i];if(!p.voice)continue;
            if(i!=id)p.clear();
            else if(!held){
                check(p.voice->Stop(),"Pause music");
                check(p.voice->SetVolume(0.f),"Pause gain");
                p.level=p.from=0;
            }
        }
        held=true;target=id;length=0;
    }
    void sync(int id,bool play,int volume,double now){
        if(id<0||id>=PaintingCount)throw std::out_of_range("Music selection");
        if(!play){hold(id);return;}
        if(!engine)open();
        if(volume!=applied){
            check(output->SetVolume(std::clamp(volume,0,100)*.01f),"Local volume");
            applied=volume;
        }
        updateGain(now);
        if(id==target&&!held)return;
        if(!parts[id].voice)load(id);
        else if(held)check(parts[id].voice->Start(),"Resume music");
        for(auto& p:parts)p.from=p.level;
        begin=now;
        length=held?.35:1.45;
        target=id;held=false;
    }
    friend struct MusicTest;
public:
    MusicPlayer()=default;
    MusicPlayer(const MusicPlayer&)=delete;
    MusicPlayer& operator=(const MusicPlayer&)=delete;
    bool fading()const{return length>0;}
    void close(){
        for(auto& p:parts)p.clear();
        if(output){output->DestroyVoice();output=nullptr;}
        if(engine){
            if(registered)engine->UnregisterForCallbacks(this);
            registered=false;engine->Release();engine=nullptr;
        }
        if(library){FreeLibrary(library);library=nullptr;}
        target=applied=-1;held=true;length=0;retryAt=0;lost.store(false);
    }
    // An unplugged device must never interfere with applying or drawing a painting.
    bool follow(int id,bool play,int volume,double now){
        if(lost.load())close();
        if(play&&now<retryAt)return false;
        try {
            sync(id,play,volume,now);
            return true;
        }catch(const std::exception&){
            close();retryAt=now+3;
            return false;
        }
    }
    ~MusicPlayer(){close();}
};
