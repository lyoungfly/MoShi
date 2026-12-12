#pragma once
// Foreground forms are emitted as antialiased geometry in the painting's space.
// Each instance has an independent phase and depth, driven by the playback clock.
inline void Motion::poetry(const Frame& f,int id){
    float t=f.time,night=f.light[3],dusk=f.light[2];
    if(id==Snow){
        float gust=42*sinf(.58f*t)+14*sinf(.81f*t);
        for(int i=0;i<585;i++){
            float k=i*2.3974f,dep=fract(i*.618034f+.23f);
            float depth2=dep*dep;
            float u=fract(.3757f*i+t*(.051f+.146f*depth2));
            float dx=1780*fract(.79153f*i+.13f-t*(.025f+.109f*depth2));
            float x=dx-54+(gust*.39f+13*sinf(t*1.43f+k)+5*sinf(u*38+k))*(.46f+depth2);
            float y=u*991-25+9*sinf(.81f*t+k);
            float a=(.45f+.46f*dep)*(.86f+.14f*sinf(4*t+k));
            float rad=.74f+2.36f*depth2;
            Color4 flake{1-.28f*night,1-.16f*night,1,a};
            if(dep>.69f)glow({x,y},{rad*1.35f,rad},flake);
            else{
                Vec p{x,y},cross{.68f*rad,.62f*rad},fall{-.93f*rad,.99f*rad};
                strip(p-cross-fall,p+cross-fall,p-cross+fall,p+cross+fall,flake);
            }
        }
        return;
    }
    if(id==Pass){
        float u=fract((t+12)/48),a=smooth(u*9)*smooth((.80f-u)*8)*(1-night);
        if(a>.001f)for(int i=0;i<7;i++){
            int rank=(i+1)/2;
            Vec p{88+1190*u-35*rank,293-93*u+(i%2?1.f:-1.f)*rank*13+8*sinf(3*u+i)};
            crow(p,8+2*sinf(i*4.f),t*(.78f+.018f*i)+i*2.4f,1,.19f*sinf(t+i),a*.76f);
        }
        return;
    }
    if(id==Prairie){
        float u=fract((t+14)/59),a=smooth(u*8)*smooth((.77f-u)*8)*(1-night);
        if(a>.002f){
            Vec p{1474-1175*u,247+39*sinf(7*u)};
            float span=24+8*sinf(6*u),bank=.27f*cosf(t*.59f);
            Color4 ink{.09f,.077f,.08f,a*.86f};
            for(float side:{-1.f,1.f}){
                Vec joint=p+Vec{side*.58f,-.13f+side*bank*.53f}*span;
                Vec tip=p+Vec{side*1.17f,-.02f+side*bank+.055f*sinf(2*t)}*span;
                strip(p,p+Vec{0,.14f*span},joint,joint+Vec{0,.145f*span},ink);
                tri(joint,joint+Vec{0,.145f*span},tip,ink);
            }
            tri(p+Vec{-.34f*span,0},p+Vec{.26f*span,-.04f*span},p+Vec{.34f*span,.20f*span},ink);
        }
    }
    if(id==Lotus){
        // Dragonflies brake and hover just above the floating leaves.
        for(int i=0;i<3;i++){
            float k=i*7.77f,ph=t*(.53f+i*.063f)+k;
            float slow=ph+.72f*sinf(ph);
            Vec p{(i==0?471.f:i==1?1038.f:844.f)+139*sinf(slow)+31*sinf(ph*2),
                  (i==0?486.f:i==1?597.f:350.f)+42*sinf(slow*1.63f)+4*cosf(t*3+k)};
            float a=(1-night)*(.88f-.44f*dusk);
            float scale=i==2?.68f:1.f;
            float sign=cosf(slow)>0?1.f:-1.f;
            Vec rear=p+Vec{-12*sign,2.5f}*scale;
            tri(p-Vec{0,1.1f},p+Vec{0,1.1f},rear,{.52f,.112f,.06f,a});
            glow(p,{2.8f,2.2f},{.12f,.17f,.11f,a});
            for(float dir:{-1.f,1.f}){
                float lift=dir*scale*(5.8f+3.1f*sinf(21*t+k));
                tri(p,p+Vec{-7*scale*sign,lift},p+Vec{2*scale*sign,lift*.81f},{1,.986f,.82f,a*.69f});
            }
        }
        for(int i=0;i<31;i++){
            float k=2.36f*i;
            float a=(.35f*dusk+night)*smooth(.28f+.73f*sinf(k+t*(.91f+.22f*cosf(k))));
            if(a<.001f)continue;
            Vec p{(i%2?549.f:1285.f)+221*cosf(k)+18*cosf(t*.63f+k),504+185*sinf(k*1.91f)+21*sinf(k+t*.81f)};
            glow(p,{9,9},{.98f,1,.34f,.21f*a});glow(p,{2.8f,2.8f},{1,1,.51f,a});
        }
        return;
    }
    if(id==Wheat||id==Prairie){
        const bool gold=id==Wheat;
        // The fine pale filaments start at actual ears and plumes in the art.
        // Integrate the changing tangent along each awn so the arc length is
        // constant under a gust. Roots stay fixed, tips follow with a delay.
        struct Tuft {float x,y,angle,arc,length;};
        constexpr Tuft ears[]={{41,543,-.73f,.71f,93},{234,653,-.53f,.69f,123},{218,799,-.32f,.74f,101},
            {385,583,-.38f,.76f,137},{342,779,-.39f,.48f,146},{555,709,-.83f,.99f,126},
            {665,671,-.31f,.51f,121},{789,758,-.65f,.88f,159},{933,856,-.56f,.89f,129},
            {1084,724,-.35f,.8f,63},{1251,809,-.76f,.98f,69}};
        constexpr Tuft grass[]={{35,657,-1.18f,.81f,136},{138,693,-1.02f,1.15f,158},{301,654,-.81f,.66f,115},
            {517,684,-.96f,.97f,186},{669,728,-.74f,.95f,127},{775,847,-.79f,.7f,186},
            {966,752,-.69f,.89f,166},{1076,709,-.19f,.87f,140},{1250,848,-.88f,.97f,153},
            {1384,879,-1.06f,.99f,174},{1536,790,-.87f,.99f,145}};
        auto& heads=gold?ears:grass;
        for(int i=0;i<11;i++){
            const auto& head=heads[i];
            for(int j=0;j<(gold?6:10);j++){
                float k=i*9.817f+j*2.318f;
                float length=head.length*(.58f+.47f*fract(k*.311f));
                float initial=head.angle+.151f*sinf(k);
                float arc=head.arc+.17f*cosf(k*3.45f);
                Vec tip{head.x+9*cosf(k),head.y+5*sinf(1.4f*k)};
                float hue=.86f+.14f*cosf(.81f*k);
                Color4 pigment{(1-.71f*night)*hue,(.917f-.16f*dusk-.53f*night)*hue,
                               (gold?.675f:.824f)*hue-.16f*dusk-.32f*night,.18f+.22f*fract(.79f*k)};
                Vec width{};
                for(int n=0;n<15;n++){
                    float u=(n+1)/15.f;
                    float w=.012f*head.x-1.85f*t-.026f*head.y+1.6f*u;
                    float gust=sinf(w)+.41f*sinf(1.81f*w+.64f*t)+.143f*cosf(4*t+k);
                    float angle=initial+arc*u+gust*u*(gold?.15f:.22f);
                    Vec tangent{cosf(angle),sinf(angle)};
                    Vec next=tip+tangent*(length/15.f);
                    Vec end=Vec{-tangent.y,tangent.x}*((gold?.86f:1.02f)*sinf(pi*u)*(.72f+.24f*cosf(k)));
                    strip(tip-width,tip+width,next-end,next+end,pigment);
                    tip=next;width=end;
                }
            }
        }
        for(int i=0;i<37;i++){
            float k=i*4.15f,u=fract(.3183f*i+t*(.033f+.026f*fract(.71f*i)));
            Vec p{(gold?1170.f:1780.f)*u-48,681+188*sinf(k)+22*sinf(t*1.3f+k)-65*u};
            glow(p,{3,1.6f},{1,.85f,.47f,.68f*smooth(u*6)*smooth(6-6*u)*(1-night)});
        }
        return;
    }
    // Tiny moths in the shaft of lamplight, never on the distant sky.
    for(int i=0;i<8;i++){
        float k=i*4.36f;
        Vec p{1543+75*sinf(k+.76f*t)+9*sinf(t*3+k),551+58*cosf(k+.69f*t)+9*sinf(4*t+k)};
        float a=(night+.5f*dusk)*(.41f+.26f*sinf(2*t+k));
        glow(p,{2.f+1.4f*cosf(16*t+k),1.7f},{1,.87f,.65f,a});
    }
}
