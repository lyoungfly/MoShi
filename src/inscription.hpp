#pragma once
#include <memory>
#include <string_view>
#include <vector>
#include "poems.hpp"

// Rasterize at the output's pixel size, independently of the painting crop.
// The three colour channels identify ink, soft edging and the vermilion seal.
inline std::unique_ptr<Gdiplus::Bitmap> makeInscription(int id,int width,int height,D3D11_VIEWPORT& area){
    using namespace Gdiplus;
    const auto& poem=poems[id];
    std::vector<std::wstring_view> lines;
    std::wstring_view verse(poem.verse);
    size_t longest=1;
    while(!verse.empty()){
        auto end=verse.find_first_of(L"，。");
        if(end){
            lines.push_back(verse.substr(0,end));
            longest=std::max(longest,lines.back().size());
        }
        if(end==verse.npos)break;
        verse.remove_prefix(end+1);
    }

    // Clear space between the moon, distant ridges and foreground subjects.
    constexpr float centers[PaintingCount]={.205f,.694f,.688f,.886f,.265f,.824f,.66f};
    float center=centers[id],margin=.065f;
    if(id==Pass)margin=.103f;
    if(id==Autumn && width<1.65f*height)center=.158f;
    if(id==Prairie && width<1.6f*height){center=.28f;margin=.13f;}
    const float em=std::min(height*.044f,width*.031f);
    const float column=1.38f*em,row=1.14f*em,pad=.96f*em;
    const int w=int(ceil(2*pad+lines.size()*column)),h=int(ceil(2*pad+(longest-1)*row));
    const int left=std::clamp(int(lround(center*width-w*.5f)),0,width-w);
    const int top=int(lround(height*margin));
    area={(float)left,(float)top,(float)w,(float)h,0,1};
    auto bitmap=std::make_unique<Bitmap>(w,h,PixelFormat32bppARGB);
    Graphics g(bitmap.get());
    g.Clear(Color(0,0,0,0));
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    std::unique_ptr<FontFamily> face;
    for(auto name:{L"STKaiti",L"KaiTi",L"SimSun",L"Microsoft YaHei UI"}){
        face=std::make_unique<FontFamily>(name);
        if(face->IsAvailable())break;
    }
    StringFormat align(StringFormat::GenericTypographic());
    align.SetAlignment(StringAlignmentCenter);
    align.SetLineAlignment(StringAlignmentCenter);
    GraphicsPath words(FillModeWinding);
    auto vertical=[&](std::wstring_view line,float x,float y,float size,float step){
        for(auto ch:line){
            words.AddString(&ch,1,face.get(),FontStyleRegular,size,PointF(x,y),&align);
            y+=step;
        }
    };
    for(size_t i=0;i<lines.size();i++)
        vertical(lines[i],pad+(lines.size()-i)*column,pad,em,row);
    const float bottom=pad+(longest-1)*row;
    vertical(poem.author,pad,bottom-(.15f+wcslen(poem.author)*.84f)*em,.78f*em,.84f*em);
    // A small, filtered copy of the strokes keeps fine type legible on foliage.
    const float reduction=std::max(1.f,em*.16f);
    Bitmap wash(int(ceil(w/reduction)),int(ceil(h/reduction)),PixelFormat32bppPARGB);
    {
        Graphics soft(&wash);
        soft.Clear(Color(0,0,0,0));
        soft.SetSmoothingMode(SmoothingModeAntiAlias);
        soft.SetPixelOffsetMode(PixelOffsetModeHalf);
        soft.ScaleTransform(float(wash.GetWidth())/w,float(wash.GetHeight())/h);
        const bool openSky=id==Pass||id==Snow||id==Wheat;
        SolidBrush edge(Color(openSky?83:151,0,255,0));
        Pen outline(&edge,.09f*em);
        outline.SetLineJoin(LineJoinRound);
        soft.DrawPath(&outline,&words);
        soft.FillPath(&edge,&words);
    }
    g.SetPixelOffsetMode(PixelOffsetModeHalf);
    g.SetInterpolationMode(InterpolationModeHighQualityBilinear);
    g.DrawImage(&wash,0,0,w,h);
    SolidBrush ink(Color(255,0,0)),seal(Color(0,0,255)),carving(Color::Black);
    Pen weight(Color(173,255,0,0),.019f*em);
    weight.SetLineJoin(LineJoinRound);
    g.DrawPath(&weight,&words);
    g.FillPath(&ink,&words);
    const float half=.42f*em;
    g.FillRectangle(&seal,pad-half,bottom-half,half*2,half*2);
    GraphicsPath stamp;
    stamp.AddString(poem.dynasty,-1,face.get(),FontStyleRegular,.76f*em,PointF(pad,bottom),&align);
    RectF bounds;stamp.GetBounds(&bounds);
    g.TranslateTransform(pad-bounds.X-bounds.Width/2,bottom-bounds.Y-bounds.Height/2);
    g.FillPath(&carving,&stamp);
    return bitmap;
}
