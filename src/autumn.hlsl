// The three channels in relief store coverage of sky, river and lattice windows.
Texture2D<float4> paper : register(t0);
Texture2D<float4> relief : register(t1);
Texture2D<float4> field : register(t2);
SamplerState border : register(s0);
SamplerState repeatS : register(s1);
cbuffer Frame : register(b0) {
    float4 light;                 // morning, midday, dusk, night
    float4 view;                  // time, cropped UV span, painting
    float4 season;                // drift in each time segment
    float4 anchor;                // artwork-specific framing, zero on Autumn
};
struct Out { float4 pos : SV_POSITION; float2 uv : TEXCOORD; };
Out canvas(uint i : SV_VertexID) {
    Out o; o.uv = float2((i<<1)&2,i&2);
    o.pos = float4(o.uv*float2(2,-2)+float2(-1,1),0,1);
    o.uv = (o.uv-.5)*view.yz+.5+anchor.xy;
    return o;
}

// At target creation only: two separable Lanczos passes fit the master
// onto the physical output grid. Logical ink/animation coordinates stay fixed.
float sincPI(float x) {
    float t=3.14159265*x;
    return abs(t)<.001 ? 1.0 : sin(t)/t;
}
float4 fitPaper(Out f):SV_TARGET {
    uint w,h;
    paper.GetDimensions(w,h);
    int2 dims=int2(w,h);
    int2 axis=int2(light.xy);
    float2 pt=f.uv*float2(w,h)-.5;
    float center=dot(pt,light.xy);
    float width=max(1.0,light.z);
    float radius=width*3.0;
    int first=int(ceil(center-radius)),last=int(floor(center+radius));
    int2 base=int2(floor(pt+.5))*(1-axis);
    float3 sum=0,lo=1,hi=0;
    float total=0;
    [loop] for(int j=first;j<=last;++j){
        float x=(j-center)/width;
        float weight=sincPI(x)*sincPI(x/3.);
        int2 xy=clamp(base+j*axis,int2(0,0),dims-1);
        float3 s=paper.Load(int3(xy,0)).rgb;
        if(abs(x)<=1.){lo=min(lo,s);hi=max(hi,s);}
        sum+=weight*s; total+=weight;
    }
    // Reject ringing, especially on the dark twigs against bright paper.
    return float4(clamp(sum/max(total,1.e-5),lo-.006,hi+.006),1.);
}
static const float2 size = float2(1672,941);
float sq(float x) {return x*x;}
float pulse(float2 x) { return exp2(-dot(x,x)); }
float h(float2 p) {
    float3 k=frac(p.xyx*float3(.1031,.1030,.0973));
    k+=dot(k,k.yzx+33.33);
    return frac((k.x+k.y)*k.z);
}
float clouds(float2 p){return field.SampleLevel(repeatS,p,0).r;}
float random(float2 p){return field.SampleLevel(repeatS,p,0).g;}
float ring(float2 p, float age, float speed) {
    float x = length(p*float2(1,4.3))-age*speed;
    return sin(.71*x)*exp2(-.004*x*x)*smoothstep(0,.65,age)*(1-smoothstep(2,5.7,age));
}
// Two independently advected layers, divided by the foothills' washes of ink.
float veil(float2 p, float t) {
    float a=clouds(p/float2(640,94)+float2(t*.007,.13));
    float b=clouds(p/float2(930,120)+float2(t*.004,-t*.0015));
    return smoothstep(.24,.74,a*.53+b*.47);
}
float feathery(float2 q,float t,float lean) {
    float z=-q.y;
    float width=3+z*.18;
    float n=clouds(float2(q.x/120,(q.y+t*10)/140));
    float d=(q.x+z*lean-(n-.5)*(14+.42*z)+sin(z*.09-t*.8)*2)/max(1,width);
    return exp2(-d*d*1.4)*smoothstep(0,6,z)*(1-smoothstep(9,122,z))*smoothstep(.12,.76,n);
}
float disc(float2 p,float radius){return 1-smoothstep(radius-.85,radius+.85,length(p));}
float glimmer(float2 p,float t) {
    float2 id=floor(p/29.);
    float s=h(id);
    float2 q=frac(p/29.)-float2(h(id+4),h(94-id))*.80-.1;
    return pulse(q*39.)*smoothstep(.73,1,s)*(.72+.28*sin(t*1.4+813*s));
}
float4 paint(Out f) : SV_TARGET {
    float t=view.x;
    float a=light.x, b=light.y, c=light.z, d=light.w;
    float2 p=f.uv*size;
    float3 m=relief.SampleLevel(border,f.uv,0).rgb;
    float2 dawn=float2(702+50*season.x,367-100*season.x);
    float2 setSun=float2(784+36*season.z,438+54*season.z);
    float2 moon=float2(560+110*season.w,238-64*season.w);
    float2 uv=f.uv;
    float ripple=0, sparkle=0, streak=0;
    float depth=saturate((p.y-642)/298);
    // Capillary waves, circular wakes and long ripples. Only the water receives these normals.
    [branch] if (m.g>.002) {
        float2 uv1=float2(p.x*.53,p.y*3.55);
        float fl=clouds(uv1/122+float2(.017,-.084)*t);
        float fl2=clouds(uv1/72+float2(-.024,-.115)*t);
        float w=sin(p.y*.82+.028*p.x-t*2+fl*9)+.6*sin(p.y*1.58-p.x*.046-t*2.9+fl2*8);
        ripple=ring(p-float2(311,820),fmod(t+1,10.6),16)
             +ring(p-float2(675,761),fmod(t+3,13.1),13)
             +ring(p-float2(105,897),fmod(t+7,11.7),18)
             +ring(p-float2(547,717),fmod(t+3,9.3),12);
        float wave=w*.42+fl*1.35+fl2-1.175+ripple*1.3;
        uv+=float2(1.4*(fl-.5)+wave*.5,1.85*wave)*(.25+depth)*m.g/size;
        sparkle=smoothstep(.80,1.11,fl*.43+fl2*.37+w*.24);
        float dx=abs(p.x-(d*moon.x+a*dawn.x+b*625+c*setSun.x)+wave*16);
        streak=exp2(-sq(dx/(25+depth*96)))*(.09+.9*smoothstep(.35,1.02,fl*.62+fl2*.36+w*.34));
    }
    // Static features land exactly on texel centers. Only the water moves.
    float2 screenUV=(uv-.5-anchor.xy)/view.yz+.5;
    float3 src=paper.SampleLevel(border,screenUV,0).rgb;
    float value=dot(src,float3(.28,.59,.13));
    float3 pigment=src-value;
    float red=saturate((src.r-src.g-.085)*4);
    float paperTooth=src.g-.901;
    float chroma=src.r-src.b;
    float sky=m.r*smoothstep(.49,.835,value)*smoothstep(.021,.115,chroma);
    float alt=saturate(p.y/490.);
    float2 q=p-setSun;
    float duskGlow=pulse(q/float2(238,152));
    float moonGlow=pulse((p-moon)/float2(163,154));
    float sunrise=pulse((p-dawn)/float2(263,212));
    float high=smoothstep(.12,.91,value);
    // Ink is separately toned from the light on the unpainted rice paper.
    float3 grey=(float3(.024,.06,.105)+float3(.91,.974,1.01)*value)*a
              + (float3(.005,.018,.022)+float3(1.03,1.065,1.06)*value)*b
              + (float3(.044,.023,.051)+float3(1.01,.805,.657)*value)*c
              + (float3(.001,.009,.034)+float3(.17,.315,.435)*value+float3(.12,.133,.122)*sq(value))*d;
    grey+=pigment*(a*.74+b*1.12+c*.82+d*.19);
    grey+=red*(a+b+c)*float3(.065,-.015,-.005);
    float mist=veil(p,t);
    float band=pulse((p-float2(785,518))/float2(1310,108));
    float far=smoothstep(.38,.84,value)*band;
    grey+=far*(a*float3(.073,.057,.023)+b*.024+c*float3(.24,.098,.013)+d*float3(.012,.043,.079));
    grey+=high*(c*duskGlow*float3(.29,.111,.016)+a*sunrise*float3(.122,.05,.004)+d*moonGlow*float3(.11,.158,.167));
    float3 morningSky=lerp(float3(.415,.644,.744),float3(1,.893,.744),alt)+float3(.229,.101,.04)*sunrise;
    float3 noonSky=lerp(float3(.411,.681,.798),float3(.985,.976,.90),alt);
    float3 duskSky=lerp(lerp(float3(.265,.253,.332),float3(.925,.429,.31),smoothstep(-.3,.88,alt)),float3(1,.761,.44),alt*alt);
    duskSky+=duskGlow*float3(.137,.044,-.035);
    float3 nightSky=lerp(float3(.019,.046,.119),float3(.189,.347,.50),alt);
    nightSky+=float3(.175,.195,.178)*moonGlow;
    float3 skyCol=morningSky*a+noonSky*b+duskSky*c+nightSky*d;
    float cloud=clouds(p/float2(1020,250)+float2(.0043*t,.144));
    float thin=veil(p+37,t*.82);
    skyCol+=(cloud-.46)*(.16-.09*d)+paperTooth*(.69-.26*d);
    skyCol+=d*glimmer(p,t)*(1-smoothstep(190,445,p.y));
    float3 milkyMoon=float3(.95,.978,.885)+(clouds((p-moon)/116)-.46)*.31;
    skyCol+=d*.082*pulse((p-moon)/70);
    skyCol=lerp(skyCol,milkyMoon,disc(p-moon,38)*d);
    skyCol=lerp(skyCol,float3(1,.989,.835),disc(p-dawn,32)*a);
    skyCol=lerp(skyCol,float3(1,.916,.495)-float3(0,.14,.157)*saturate(q.y/42),disc(q,45)*c);
    float wisp=thin*smoothstep(60,410,p.y)*.21;
    skyCol=lerp(skyCol,lerp(float3(.999,.966,.877),float3(.295,.44,.62),d),wisp);
    float3 col=lerp(grey,skyCol,sky);
    // Remove the light matte of fine branches at sunset. Restore the original ink at the core.
    float covered=m.r*smoothstep(425,557,p.x)*(1-smoothstep(287,379,p.y))*
        (1-smoothstep(.14,.31,src.r-src.g))*smoothstep(.18,.41,value);
    float3 wood=a*float3(.164,.19,.203)+b*float3(.147,.152,.152)+c*float3(.154,.079,.073)+d*float3(.012,.029,.06);
    float3 branch=lerp(wood,skyCol,saturate((value-.204)/.678));
    col=lerp(col,branch,covered*(1-.67*smoothstep(1430,1547,p.x)*(1-smoothstep(.26,.78,value))));
    // Morning valley fog crosses the ridges but stays behind the houses.
    float fog=mist*band*smoothstep(.325,.83,value)*(.44*a+.136*b+.194*c+.26*d);
    float3 haze=a*float3(1,.975,.924)+b*float3(.951,.983,1)+c*float3(1,.73,.534)+d*float3(.254,.426,.562);
    col=lerp(col,haze,fog);
    float breath=sin(t*3.1)+.44*sin(t*6.2+.7)+.9*sin(t*.88);
    float lamp=(.1*a+.61*c+.98*d)*(.961+.025*breath);
    [branch] if(p.x<605 && p.y>255 && p.y<644) {
        float smoke=feathery(p-float2(235,459),t,.68)+.82*feathery(p-float2(466,541),t+5,.58);
        col=lerp(col,haze,smoke*(.58*a+.22*b+.6*c+.21*d));
        float k=pulse((p-float2(173,556))/float2(30,31))+.61*pulse((p-float2(301,492))/20)+
              .65*pulse((p-float2(480,579))/21)+.47*pulse((p-float2(535,579))/17);
        col+=lamp*k*float3(.38,.169,.032);
        col=lerp(col,float3(1.0,.733,.3),m.b*lamp*(.64+.45*smoothstep(.13,.28,value)));
    }
    [branch] if(m.g>.002) {
        float3 refl=a*float3(.75,.63,.47)+b*float3(.53,.6,.65)+c*float3(1,.568,.191)+d*float3(.679,.879,1);
        float lampLine=exp2(-sq((p.x-170)/(10+17*depth)))*pulse(float2(0,(p.y-782)/58));
        col+=m.g*(refl*(streak*(.26+.56*c+.55*d)+sparkle*(.4-.2*d)+ripple*.09)+
                 lamp*lampLine*(.18+sparkle*1.8+random(p*float2(.0009,.007)+float2(.1,t*.035))*.23)*float3(1,.44,.111));
        col=lerp(col,haze,m.g*mist*(1-smoothstep(674,763,p.y))*(.3*a+.088*b+.11*c+.16*d));
    }
    float2 xy=(f.uv-.5)*1.5;
    col*=1-dot(xy,xy)*(.066+.088*c+.164*d);
    col+=(h(f.pos.xy)-.5)/380.;
    return float4(saturate(col),1);
}

struct Mark {float2 xy:POSITION; float4 colour:COLOR;};
struct Dye {float4 pos:SV_POSITION; float4 colour:COLOR;};
Dye brush(Mark i) {
    Dye o; o.pos=float4(((i.xy/size-.5-anchor.xy)/view.yz)*float2(2,-2),0,1);
    o.colour=i.colour; return o;
}
float4 tint(Dye i):SV_TARGET{return i.colour;}

// A small screen-space pass after the moving scenery. Reuse the same glyph
// coverage throughout the day, changing pigment with the light.
float4 inscribe(Out f):SV_TARGET {
    float2 uv=(f.uv-.5-anchor.xy)/view.yz+.5;
    float4 mask=paper.SampleLevel(border,uv,0);
    // Keep the letters and their edging distinct even halfway through twilight.
    float night=step(.43,light.w);
    float3 ivory=float3(1,.965,.855), ink=float3(.066,.103,.108);
    float3 pigment=lerp(ink,ivory,night);
    float3 edge=lerp(ivory,ink,night);
    float3 seal=lerp(float3(.72,.168,.104),float3(.89,.29,.17),night);
    float3 col=mask.r*pigment+mask.g*edge+mask.b*seal+ivory*saturate(1-mask.r-mask.g-mask.b);
    return float4(col,mask.a);
}
