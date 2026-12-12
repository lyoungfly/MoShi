#pragma once
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <gdiplus.h>
#include <shlwapi.h>
#include <memory>
#include <stdexcept>
#include <string>
#include "scene.hpp"
#include "regions.hpp"
#include "inscription.hpp"
using Microsoft::WRL::ComPtr;
using namespace Gdiplus;
using std::wstring;
using std::unique_ptr;
constexpr DXGI_FORMAT fmt=DXGI_FORMAT_B8G8R8A8_UNORM;
inline void check(HRESULT result,const char *what) {
    if(FAILED(result)){
        char info[200];
        snprintf(info,sizeof(info),"%s (0x%08lx)",what,(unsigned long)result);
        throw std::runtime_error(info);
    }
}
struct Resource {
    void* data;
    DWORD bytes;
    explicit Resource(int id){
        HRSRC h=FindResourceW(nullptr,MAKEINTRESOURCEW(id),RT_RCDATA);
        if(!h)throw std::runtime_error("Missing embedded painting or shader: "+std::to_string(id));
        bytes=SizeofResource(nullptr,h);
        data=LockResource(LoadResource(nullptr,h));
        if(!bytes||!data)throw std::runtime_error("Resource not found");
    }
};
inline ComPtr<ID3DBlob> compile(const char *name,const char *model,bool verse=false) {
    auto s=Resource(11);
    std::string source(static_cast<const char*>(s.data),s.bytes);
    if(verse){
        auto poem=Resource(12);
        source+="\n";
        source.append(static_cast<const char*>(poem.data),poem.bytes);
    }
    ComPtr<ID3DBlob> code,err;
    auto hr=D3DCompile(source.data(),source.size(),verse?"poetry.hlsl":"autumn.hlsl",nullptr,nullptr,name,model,D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&code,&err);
    if(FAILED(hr)&&err)throw std::runtime_error((char*)err->GetBufferPointer());
    check(hr,"HLSL");return code;
}
struct Target {
    int w{},h{};
    ComPtr<ID3D11Texture2D> surface,readable,ms;
    ComPtr<ID3D11RenderTargetView> rtv;
    ComPtr<IDXGISwapChain> swap;
    ComPtr<ID3D11ShaderResourceView> nativePaper,inscription;
    D3D11_VIEWPORT inscriptionArea{};
    int fitted=-1;
    void reset(){fitted=-1;nativePaper.Reset();inscription.Reset();rtv.Reset();ms.Reset();surface.Reset();readable.Reset();swap.Reset();w=h=0;}
};
struct Renderer {
    bool software=false;
    ComPtr<ID3D11Device> dev;
    ComPtr<ID3D11DeviceContext> ctx;
    ComPtr<IDXGIFactory> factory;
    ComPtr<ID3D11VertexShader> vs,brush;
    ComPtr<ID3D11PixelShader> ps,tint,fit,verse,lettering;
    int current=-1;
    UINT paperW=0,paperH=0;
    ComPtr<ID3D11SamplerState> clamp,repeat;
    ComPtr<ID3D11ShaderResourceView> painting,mask,noise;
    ComPtr<ID3D11Buffer> constant,vertices;
    ComPtr<ID3D11InputLayout> layout;
    ComPtr<ID3D11BlendState> blend;
    ComPtr<ID3D11RasterizerState> raster;
    Motion motion;
    void texture(int w,int h,void *pixel,int pitch,ID3D11ShaderResourceView** v) {
        D3D11_TEXTURE2D_DESC desc={};
        desc.Width=w;desc.Height=h;desc.MipLevels=desc.ArraySize=desc.SampleDesc.Count=1;
        desc.Format=fmt;desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;desc.Usage=D3D11_USAGE_IMMUTABLE;
        D3D11_SUBRESOURCE_DATA initial={pixel,(UINT)pitch,0};
        ComPtr<ID3D11Texture2D> tex;
        check(dev->CreateTexture2D(&desc,&initial,&tex),"image");
        check(dev->CreateShaderResourceView(tex.Get(),nullptr,v),"SRV");
    }
    void fromBmp(Bitmap &image,ID3D11ShaderResourceView** v) {
        const int width=(int)image.GetWidth(),height=(int)image.GetHeight();
        if(width<1||height<1)throw std::runtime_error("Invalid texture");
        Rect rect(0,0,width,height);
        BitmapData bits;
        if(image.LockBits(&rect,ImageLockModeRead,PixelFormat32bppARGB,&bits)!=Ok)throw std::runtime_error("Loading the painting failed");
        texture(width,height,bits.Scan0,bits.Stride,v);
        image.UnlockBits(&bits);
    }
    void choose(int id){
        if(id<0||id>=PaintingCount)throw std::out_of_range("Invalid scene index");
        if(id==current)return;
        Resource raw(poems[id].resource);
        ComPtr<IStream> stream;
        stream.Attach(SHCreateMemStream((const BYTE*)raw.data,raw.bytes));
        if(!stream)throw std::runtime_error("Cannot read painting");
        Bitmap img(stream.Get(),FALSE);
        if(img.GetWidth()!=3840||img.GetHeight()!=2160)throw std::runtime_error("Expected a UHD painting");
        ComPtr<ID3D11ShaderResourceView> nextPaper,nextMask;
        fromBmp(img,&nextPaper);
        Bitmap masks(int(W),int(H),PixelFormat32bppARGB);
        if(id!=Autumn)paintRegions(masks,id);
        else autumnRegions(masks);
        fromBmp(masks,&nextMask);
        // Commit as a pair. Failed decoding leaves the active scene intact.
        painting=nextPaper;mask=nextMask;current=id;
        paperW=img.GetWidth();paperH=img.GetHeight();
    }
    static void autumnRegions(Bitmap& masks){
        {
            Graphics g(&masks);g.Clear(Color::Black);
            g.SetSmoothingMode(SmoothingModeAntiAlias);
            SolidBrush sky(Color(255,255,0,0)),river(Color(255,0,255,0)),lamp(Color(255,0,0,255));
            auto fill=[&](SolidBrush& col,std::initializer_list<Point> v){
                g.FillPolygon(&col,v.begin(),(int)v.size());
            };
            fill(sky,{{-4,-4},{1677,-4},{1677,332},{1505,341},{1441,379},{1385,360},{1354,367},{1322,337},{1282,366},{1218,388},{1163,366},{1112,394},{1096,411},{1052,405},{1006,443},{978,448},{934,466},{915,463},{884,489},{858,487},{820,506},{778,513},{718,480},{683,475},{654,437},{622,424},{592,400},{550,410},{511,303},{415,244},{349,216},{313,126},{275,94},{232,120},{203,30},{144,28},{78,60},{-4,76}});
            fill(river,{{0,729},{78,719},{140,710},{191,704},{230,696},{289,695},{347,696},{374,692},{434,689},{506,680},{596,673},{624,671},{638,666},{756,665},{776,670},{903,672},{960,679},{921,702},{928,719},{856,720},{840,735},{819,737},{798,748},{862,763},{841,788},{804,791},{793,802},{776,796},{744,795},{720,812},{706,806},{692,816},{816,843},{792,880},{740,880},{680,888},{656,912},{614,941},{0,941}});
            fill(river,{{659,656},{703,652},{748,653},{744,668},{677,668}});
            SolidBrush land(Color::Black);
            fill(land,{{364,888},{385,875},{408,874},{420,880},{439,853},{478,839},{520,839},{540,858},{574,865},{589,888},{528,898},{421,896}});
            fill(land,{{587,870},{615,859},{650,859},{688,872},{642,878}});
            fill(lamp,{{161,541},{185,543},{185,569},{161,568}});
            fill(lamp,{{298,482},{305,484},{305,502},{298,502}});
            fill(lamp,{{472,571},{488,570},{488,588},{472,590}});
            fill(lamp,{{532,571},{539,571},{539,585},{532,586}});
            for(int i=165;i<185;i+=6)g.FillRectangle(&land,i,541,2,29);
            for(int j=549;j<569;j+=8)g.FillRectangle(&land,161,j,25,1);
            g.FillRectangle(&land,479,570,2,20);
            g.FillRectangle(&land,473,578,16,1);
            g.FillRectangle(&land,298,492,8,1);
        }
        // Feather the distant ridges vertically. Use the original pigment to resolve fine edges.
        Rect area(0,0,(int)W,(int)H);BitmapData mb;
        if(masks.LockBits(&area,ImageLockModeRead|ImageLockModeWrite,PixelFormat32bppARGB,&mb)!=Ok)throw std::runtime_error("mask");
        for(int x=0;x<(int)W;x++){
            auto r=(BYTE*)mb.Scan0+x*4+2;
            int y=0;
            while(y<540 && r[y*mb.Stride]>128)++y;
            int edge=y+((x>541&&x<995)?0:16);
            int width=(x>541&&x<995)?30:19;
            for(int j=0;j<572;j++)r[j*mb.Stride]=(BYTE)(255*smooth(.5f+(edge-j)/float(width*2)));
        }
        masks.UnlockBits(&mb);
    }
    void makeTextures(){
        choose(Autumn);
        // Tileable fractional Brownian motion. Built once, independent of frame rate.
        constexpr int N=512;
        std::vector<float> rnd(N*N);
        uint32_t state=334757;
        for(auto& v:rnd){state=state*1664525u+1013904223u;v=(state>>8)*(1.f/16777216.f);}
        std::vector<uint32_t> noiseField(N*N);
        for(int y=0;y<N;y++)for(int x=0;x<N;x++){
            float v=0,amp=.47f,total=0;
            for(int k=8;k<=N;k*=2){
                float tx=x*(k/float(N)),ty=y*(k/float(N));
                float u=smooth(fract(tx)),w=smooth(fract(ty));
                auto n=[&](int i,int j){return rnd[((int(ty)+j)%k)*N+(int(tx)+i)%k];};
                v+=amp*((n(0,0)*(1-u)+n(1,0)*u)*(1-w)+(n(0,1)*(1-u)+n(1,1)*u)*w);
                total+=amp;amp*=.62f;
            }
            noiseField[y*N+x]=0xff000000u|(int(sat(.5f+(v/total-.5f)*1.28f)*255)<<16)|(int(255*rnd[y*N+x])<<8);
        }
        texture(N,N,noiseField.data(),N*4,&noise);
    }
    void init(){
        auto start=[&](D3D_DRIVER_TYPE type){
            return D3D11CreateDevice(nullptr,type,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,nullptr,0,D3D11_SDK_VERSION,&dev,nullptr,&ctx);};
        if(FAILED(start(D3D_DRIVER_TYPE_HARDWARE))){
            check(start(D3D_DRIVER_TYPE_WARP),"Direct3D");software=true;
        }
        ComPtr<IDXGIDevice> dx;ComPtr<IDXGIAdapter> adapter;
        check(dev.As(&dx),"DXGI");
        check(dx->GetAdapter(&adapter),"GPU");
        check(adapter->GetParent(IID_PPV_ARGS(&factory)),"DXGI factory");
        auto v=compile("canvas","vs_4_0"),p=compile("paint","ps_4_0"),u=compile("brush","vs_4_0"),b=compile("tint","ps_4_0");
        check(dev->CreateVertexShader(v->GetBufferPointer(),v->GetBufferSize(),nullptr,&vs),"canvas");
        check(dev->CreateVertexShader(u->GetBufferPointer(),u->GetBufferSize(),nullptr,&brush),"brush");
        check(dev->CreatePixelShader(p->GetBufferPointer(),p->GetBufferSize(),nullptr,&ps),"paint");
        auto pv=compile("versePaint","ps_4_0",true);
        check(dev->CreatePixelShader(pv->GetBufferPointer(),pv->GetBufferSize(),nullptr,&verse),"poem");
        auto ink=compile("inscribe","ps_4_0");
        check(dev->CreatePixelShader(ink->GetBufferPointer(),ink->GetBufferSize(),nullptr,&lettering),"inscription");
        check(dev->CreatePixelShader(b->GetBufferPointer(),b->GetBufferSize(),nullptr,&tint),"tint");
        auto filter=compile("fitPaper","ps_4_0");
        check(dev->CreatePixelShader(filter->GetBufferPointer(),filter->GetBufferSize(),nullptr,&fit),"resampler");
        D3D11_INPUT_ELEMENT_DESC attrs[]={
            {"POSITION",0,DXGI_FORMAT_R32G32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"COLOR",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,8,D3D11_INPUT_PER_VERTEX_DATA,0}};
        check(dev->CreateInputLayout(attrs,2,u->GetBufferPointer(),u->GetBufferSize(),&layout),"layout");
        D3D11_SAMPLER_DESC sm{};
        sm.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;sm.MaxLOD=D3D11_FLOAT32_MAX;sm.ComparisonFunc=D3D11_COMPARISON_NEVER;
        sm.AddressU=sm.AddressV=sm.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
        check(dev->CreateSamplerState(&sm,&clamp),"sample");
        sm.AddressU=sm.AddressV=sm.AddressW=D3D11_TEXTURE_ADDRESS_WRAP;
        check(dev->CreateSamplerState(&sm,&repeat),"repeat");
        D3D11_BUFFER_DESC bd{};
        bd.ByteWidth=sizeof(Frame);bd.BindFlags=D3D11_BIND_CONSTANT_BUFFER;bd.Usage=D3D11_USAGE_DEFAULT;
        check(dev->CreateBuffer(&bd,nullptr,&constant),"frame");
        bd.ByteWidth=sizeof(Vertex)*16384;bd.BindFlags=D3D11_BIND_VERTEX_BUFFER;bd.Usage=D3D11_USAGE_DYNAMIC;bd.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;
        check(dev->CreateBuffer(&bd,nullptr,&vertices),"vertices");
        D3D11_BLEND_DESC al{};auto& bl=al.RenderTarget[0];
        bl.BlendEnable=TRUE;bl.SrcBlend=D3D11_BLEND_SRC_ALPHA;bl.DestBlend=D3D11_BLEND_INV_SRC_ALPHA;bl.BlendOp=D3D11_BLEND_OP_ADD;
        bl.SrcBlendAlpha=D3D11_BLEND_ONE;bl.DestBlendAlpha=D3D11_BLEND_INV_SRC_ALPHA;bl.BlendOpAlpha=D3D11_BLEND_OP_ADD;
        bl.RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_ALL;
        check(dev->CreateBlendState(&al,&blend),"alpha");
        D3D11_RASTERIZER_DESC rs{};rs.CullMode=D3D11_CULL_NONE;rs.FillMode=D3D11_FILL_SOLID;rs.DepthClipEnable=TRUE;rs.MultisampleEnable=TRUE;
        check(dev->CreateRasterizerState(&rs,&raster),"raster");
        makeTextures();
    }
    // Bake a single texture for each output size. No neural inference or
    // multi-tap filtering is needed in the per-frame desktop path.
    static float cropRatio(int w,int h){return (w*9.f)/(h*16.f);}
    float frameShift(float span,bool horizontal)const{
        float edge=(1.f-span)*.5f;
        if(horizontal){
            // Keep the two horses together. Other scenes can stay centered.
            if(current==Pass)return std::clamp(.970f-(1-edge),0.f,edge);
            if(current==Wheat)return std::clamp(.952f-(1-edge),0.f,edge);
            if(current==Snow)return -std::max(0.f,edge-.09f);
        }else{
            if(current==Lotus)return -std::max(0.f,edge-.012f);
            if(current==Snow)return std::clamp(.948f-(1-edge),0.f,edge);
            if(current==Buckwheat||current==Wheat)return -std::max(0.f,edge-.086f);
        }
        return 0;
    }
    ComPtr<ID3D11ShaderResourceView> resizePass(ID3D11ShaderResourceView* source,
            int width,int height,bool horizontal,float crop,float scale) {
        D3D11_TEXTURE2D_DESC td{};
        td.Width=width;td.Height=height;td.SampleDesc.Count=td.MipLevels=td.ArraySize=1;
        td.Format=fmt;td.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_RENDER_TARGET;
        ComPtr<ID3D11Texture2D> pixels;
        ComPtr<ID3D11RenderTargetView> dest;
        ComPtr<ID3D11ShaderResourceView> sampled;
        check(dev->CreateTexture2D(&td,nullptr,&pixels),"paper texture");
        check(dev->CreateRenderTargetView(pixels.Get(),nullptr,&dest),"paper target");
        check(dev->CreateShaderResourceView(pixels.Get(),nullptr,&sampled),"paper source");
        Frame f{};
        f.light[horizontal?0:1]=1.f;
        f.light[2]=scale;
        if(horizontal) f.dx=crop; else f.dy=crop;
        f.anchor[horizontal?0:1]=frameShift(crop,horizontal);
        D3D11_VIEWPORT vp={0,0,(float)width,(float)height,0,1};
        ctx->RSSetViewports(1,&vp);ctx->RSSetState(raster.Get());
        ctx->OMSetRenderTargets(1,dest.GetAddressOf(),nullptr);
        ctx->OMSetBlendState(nullptr,nullptr,0xffffffff);
        ctx->UpdateSubresource(constant.Get(),0,nullptr,&f,0,0);
        ctx->VSSetConstantBuffers(0,1,constant.GetAddressOf());
        ctx->PSSetConstantBuffers(0,1,constant.GetAddressOf());
        ctx->PSSetShaderResources(0,1,&source);
        ctx->IASetInputLayout(nullptr);
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetShader(vs.Get(),nullptr,0);ctx->PSSetShader(fit.Get(),nullptr,0);
        ctx->Draw(3,0);
        ID3D11ShaderResourceView* empty=nullptr;
        ctx->PSSetShaderResources(0,1,&empty);
        ctx->OMSetRenderTargets(0,nullptr,nullptr);
        return sampled;
    }
    void preparePaper(Target& a){
        float ratio=cropRatio(a.w,a.h);
        float dx=std::min(1.f,ratio),dy=std::min(1.f,1.f/ratio);
        ComPtr<ID3D11ShaderResourceView> tmp=painting;
        if((UINT)a.w!=paperW||dx!=1.f)
            tmp=resizePass(painting.Get(),a.w,paperH,true,dx,paperW*dx/a.w);
        if((UINT)a.h!=paperH||dy!=1.f)
            tmp=resizePass(tmp.Get(),a.w,a.h,false,dy,paperH*dy/a.h);
        a.nativePaper=tmp;a.fitted=current;a.inscription.Reset();
    }
    void create(Target& a,int width,int height,HWND wnd=nullptr){
        ctx->OMSetRenderTargets(0,nullptr,nullptr);a.reset();a.w=width;a.h=height;
        preparePaper(a);
        if(wnd) {
            DXGI_SWAP_CHAIN_DESC desc={};desc.BufferDesc.Width=width;desc.BufferDesc.Height=height;
            desc.BufferDesc.Format=fmt;desc.SampleDesc.Count=1;desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
            desc.BufferCount=2;desc.OutputWindow=wnd;desc.Windowed=TRUE;
            desc.SwapEffect=DXGI_SWAP_EFFECT_DISCARD;
            check(factory->CreateSwapChain(dev.Get(),&desc,&a.swap),"desktop surface");
            factory->MakeWindowAssociation(wnd,DXGI_MWA_NO_ALT_ENTER|DXGI_MWA_NO_WINDOW_CHANGES);
            check(a.swap->GetBuffer(0,IID_PPV_ARGS(&a.surface)),"back buffer");
        }else{
            D3D11_TEXTURE2D_DESC desc={};desc.Width=width;desc.Height=height;
            desc.Format=fmt;desc.MipLevels=desc.ArraySize=desc.SampleDesc.Count=1;
            desc.BindFlags=D3D11_BIND_RENDER_TARGET;
            check(dev->CreateTexture2D(&desc,nullptr,&a.surface),"render surface");
            desc.BindFlags=0;desc.Usage=D3D11_USAGE_STAGING;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
            check(dev->CreateTexture2D(&desc,nullptr,&a.readable),"staging");
        }
        UINT quality=0;
        if(!software && width<=4096 && height<=2400 &&
           SUCCEEDED(dev->CheckMultisampleQualityLevels(fmt,4,&quality)) && quality){
            D3D11_TEXTURE2D_DESC ms{};ms.Width=width;ms.Height=height;ms.MipLevels=ms.ArraySize=1;
            ms.BindFlags=D3D11_BIND_RENDER_TARGET;ms.Format=fmt;ms.SampleDesc.Count=4;
            dev->CreateTexture2D(&ms,nullptr,&a.ms);
        }
        check(dev->CreateRenderTargetView(a.ms?a.ms.Get():a.surface.Get(),nullptr,&a.rtv),"target");
    }
    void drawInscription(Target& a){
        if(!a.inscription){
            auto mask=makeInscription(current,a.w,a.h,a.inscriptionArea);
            fromBmp(*mask,&a.inscription);
        }
        ctx->RSSetViewports(1,&a.inscriptionArea);
        ctx->PSSetShaderResources(0,1,a.inscription.GetAddressOf());
        ctx->IASetInputLayout(nullptr);
        ctx->VSSetShader(vs.Get(),nullptr,0);
        ctx->PSSetShader(lettering.Get(),nullptr,0);
        ctx->OMSetBlendState(blend.Get(),nullptr,0xffffffff);
        ctx->Draw(3,0);
    }
    void draw(Target& a,Frame f,float t,bool showPoem=false) {
        // Preview, fullscreen and each monitor can be inactive during a switch.
        if(a.fitted!=current)preparePaper(a);
        f.painting=float(current);
        float ratio=cropRatio(a.w,a.h);f.dx=std::min(1.f,ratio);f.dy=std::min(1.f,1.f/ratio);
        f.anchor[0]=frameShift(f.dx,true);f.anchor[1]=frameShift(f.dy,false);
        f.time=t;
        D3D11_VIEWPORT vp={0,0,(float)a.w,(float)a.h,0,1};
        ctx->RSSetViewports(1,&vp);ctx->RSSetState(raster.Get());
        ctx->OMSetRenderTargets(1,a.rtv.GetAddressOf(),nullptr);
        ctx->OMSetBlendState(nullptr,nullptr,0xffffffff);
        ctx->UpdateSubresource(constant.Get(),0,nullptr,&f,0,0);
        ctx->VSSetConstantBuffers(0,1,constant.GetAddressOf());ctx->PSSetConstantBuffers(0,1,constant.GetAddressOf());
        ID3D11SamplerState* sm[]={clamp.Get(),repeat.Get()};ctx->PSSetSamplers(0,2,sm);
        ID3D11ShaderResourceView* tex[]={a.nativePaper.Get(),mask.Get(),noise.Get()};ctx->PSSetShaderResources(0,3,tex);
        ctx->IASetInputLayout(nullptr);ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetShader(vs.Get(),nullptr,0);ctx->PSSetShader(current==Autumn?ps.Get():verse.Get(),nullptr,0);
        ctx->Draw(3,0);
        motion.animate(f);
        if(motion.v.size()>16384)throw std::runtime_error("Too many particles");
        if(!motion.v.empty()){
            D3D11_MAPPED_SUBRESOURCE map{};
            check(ctx->Map(vertices.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&map),"particles");
            memcpy(map.pData,motion.v.data(),motion.v.size()*sizeof(Vertex));
            ctx->Unmap(vertices.Get(),0);
            UINT stride=sizeof(Vertex),offset=0;
            ctx->IASetVertexBuffers(0,1,vertices.GetAddressOf(),&stride,&offset);ctx->IASetInputLayout(layout.Get());
            ctx->VSSetShader(brush.Get(),nullptr,0);ctx->PSSetShader(tint.Get(),nullptr,0);
            ctx->OMSetBlendState(blend.Get(),nullptr,0xffffffff);
            ctx->Draw((UINT)motion.v.size(),0);
        }
        if(showPoem)drawInscription(a);
        ID3D11ShaderResourceView* clear[3]={};
        ctx->PSSetShaderResources(0,3,clear);
        ctx->OMSetRenderTargets(0,nullptr,nullptr);
        if(a.ms)ctx->ResolveSubresource(a.surface.Get(),0,a.ms.Get(),0,fmt);
        if(a.swap)check(a.swap->Present(0,0),"present");
    }
    void copy(Target& a,BYTE *pixels,int stride) {
        ctx->CopyResource(a.readable.Get(),a.surface.Get());
        D3D11_MAPPED_SUBRESOURCE map{};
        check(ctx->Map(a.readable.Get(),0,D3D11_MAP_READ,0,&map),"read frame");
        for(int y=0;y<a.h;y++)memcpy(pixels+y*stride,(BYTE*)map.pData+y*map.RowPitch,a.w*4);
        ctx->Unmap(a.readable.Get(),0);
    }
    unique_ptr<Bitmap> still(Target& a,Frame f,float t,bool showPoem=false) {
        draw(a,f,t,showPoem);auto bmp=std::make_unique<Bitmap>(a.w,a.h,PixelFormat32bppARGB);
        Rect r(0,0,a.w,a.h);BitmapData b;
        if(bmp->LockBits(&r,ImageLockModeWrite,PixelFormat32bppARGB,&b)!=Ok)throw std::runtime_error("readback");
        copy(a,(BYTE*)b.Scan0,b.Stride);
        bmp->UnlockBits(&b);
        return bmp;
    }
};

