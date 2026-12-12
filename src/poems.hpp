#pragma once
#include <string>
// Index order is shared by the panel, cover strip, shader and samples.
// Read only the current master. The 7-card strip is a small offline render.
enum Painting { Autumn, Pass, Snow, Prairie, Lotus, Wheat, Buckwheat, PaintingCount };
struct Poem {
    int resource;
    const wchar_t *title, *card, *dynasty, *author, *verse;
    int featured;
    std::wstring credit()const{return std::wstring(L"〔")+dynasty+L"〕 "+author;}
};
constexpr Poem poems[PaintingCount]={
    {10,L"天净沙·秋思",L"天净沙·秋思",L"元",L"马致远",L"枯藤老树昏鸦，小桥流水人家，古道西风瘦马。夕阳西下，断肠人在天涯。",2},
    {20,L"使至塞上",L"使至塞上",L"唐",L"王维",L"大漠孤烟直，长河落日圆。",2},
    {21,L"陇西行",L"陇西行",L"唐",L"王维",L"关山正飞雪，烽戍断无烟。",1},
    {22,L"出塞作",L"出塞作",L"唐",L"王维",L"暮云空碛时驱马，秋日平原好射雕。",2},
    {23,L"池上二绝·其二",L"池上二绝·其二",L"唐",L"白居易",L"小娃撑小艇，偷采白莲回。不解藏踪迹，浮萍一道开。",1},
    {24,L"观刈麦",L"观刈麦",L"唐",L"白居易",L"田家少闲月，五月人倍忙。夜来南风起，小麦覆陇黄。",0},
    {25,L"村夜",L"村夜",L"唐",L"白居易",L"霜草苍苍虫切切，村南村北行人绝。独出前门望野田，月明荞麦花如雪。",3}
};
struct Song {const wchar_t *title, *timbre;};
constexpr Song songs[]={
    {L"古道归鸦",L"二胡 · 古筝"},
    {L"长河落日",L"洞箫 · 古筝"},
    {L"关山飞雪",L"琵琶 · 箫"},
    {L"暮云驰马",L"胡琴 · 鼓"},
    {L"浮萍一道",L"竹笛 · 古筝"},
    {L"南风麦浪",L"竹笛 · 阮"},
    {L"月照荞花",L"古琴 · 箫"}
};
static_assert(sizeof(songs)/sizeof(Song)==PaintingCount);
constexpr int coverW=352,coverH=198;
