// This entry point shares the original canvas, Lanczos pass, samplers,
// time weights and noise functions. The original "paint" pass is unchanged.
// view.w contains the current painting index. All regions are painting-local.
float beacon(float2 p,float t){
    float rise=347-p.y;
    float width=4.7+rise*.033;
    float n=clouds(float2(p.x/96,(p.y+t*25)/140));
    float thread=clouds(float2(p.x/30,(p.y+t*19)/53));
    float center=1412+rise*.022+(.9+rise*.006)*sin(.049*rise-t*.9)
                      +(n-.5)*(10+rise*.074);
    float offset=(p.x-center)/max(1,width*(.67+.62*thread));
    return exp2(-offset*offset)*smoothstep(0,11,rise)*(1-smoothstep(118,305,rise))
        *(.32+.54*n+.33*thread);
}
float4 versePaint(Out f):SV_TARGET {
    float a=light.x,b=light.y,c=light.z,d=light.w,t=view.x;
    int id=(int)view.w;
    bool desert=id==1, snow=id==2, steppe=id==3, pond=id==4, grain=id==5, village=id==6;
    float2 p=f.uv*size;
    float3 region=relief.SampleLevel(border,f.uv,0).rgb;
    float2 fieldUV=(f.uv-.5-anchor.xy)/view.yz+.5;
    float3 src=paper.SampleLevel(border,fieldUV,0).rgb;
    float value=dot(src,float3(.27,.60,.13));
    float3 ink=src-value;
    float2 pos; // x of the day's arc, height of the far hills
    if(desert)pos=float2(588,453);
    else if(snow)pos=float2(818,350);
    else if(steppe)pos=float2(1234,433);
    else if(pond)pos=float2(751,124);
    else if(grain)pos=float2(1057,298);
    else pos=float2(671,395);
    float scale=pond?.49:snow?.79:1.;
    float2 dawn=float2(pos.x-108*scale+75*season.x*scale,pos.y-scale*(68+111*season.x));
    float2 setting=float2(pos.x-32*scale+65*season.z*scale,pos.y-scale*(109-68*season.z));
    float2 moon=float2(pos.x-96*scale+149*season.w*scale,pos.y*(.53-.215*season.w));
    if(steppe)moon.x+=39;
    if(desert)moon.x+=233;
    if(grain)moon.x-=57;
    // Keep the celestial arc clear of the upper edge on wide monitors
    // whenever the crop contains enough sky to show it.
    float top=(.5-.5*view.z+anchor.y)*size.y;
    if(top>0 && top+107*scale<pos.y){
        moon.y=max(moon.y,top+59*scale);
        dawn.y=max(dawn.y,top+50*scale);
    }
    float dawnG=pulse((p-dawn)/float2(297,175));
    float setG=pulse((p-setting)/float2(288,189));
    float moonG=pulse((p-moon)/float2(181,159));
    float alt=saturate(p.y/pos.y);
    float2 flow=float2(-t*(steppe?.011:.0047),.08+.0014*t);
    float vapor=clouds(p/float2(1090,232)+flow);
    float vapor2=clouds(p/float2(585,116)+flow*1.47);
    float fume=.60*vapor+.40*vapor2;
    float3 glowMorning=float3(1,.77,.41),glowDusk=float3(1,.48,.16),glowNight=float3(.64,.845,1);
    // Pigments respond independently of the unpainted paper. Bright details
    // of snow and flowers retain their contrast even at night.
    float3 grey=(float3(.019,.04,.074)+float3(.951,.973,.988)*value+ink*.87)*a
               +(src*float3(1.014,1.018,1.02)+float3(0,.003,.006))*b
               +(float3(.052,.024,.053)+float3(.972,.759,.637)*value+ink*.78)*c
               +(float3(.006,.016,.047)+float3(.131,.247,.391)*value
                   +float3(.111,.116,.110)*sq(value)+ink*.172)*d;
    float high=smoothstep(.27,.92,value);
    grey+=high*(a*dawnG*float3(.121,.077,.022)+c*setG*float3(.22,.081,.011)+d*moonG*float3(.085,.122,.153));
    float3 morning=lerp(float3(.479,.687,.778),float3(.997,.91,.774),alt);
    float3 noon=lerp(float3(.441,.703,.838),float3(.971,.953,.872),alt);
    float3 night=lerp(float3(.023,.044,.116),float3(.203,.339,.486),alt);
    float3 dusk=lerp(float3(.297,.258,.371),float3(.963,.483,.321),smoothstep(-.07,.87,alt));
    dusk=lerp(dusk,float3(1,.739,.461),alt*alt);
    if(snow){
        morning=lerp(morning,float3(.847,.851,.917),.51);
        noon=lerp(noon,float3(.829,.857,.917),.72);
        dusk=lerp(dusk,float3(.59,.579,.686),.65);
        night+=.048;
        grey+=d*sq(value)*float3(.042,.056,.061);
    }
    if(pond||village){
        dusk=lerp(dusk,float3(.602,.541,.643),pond?.28:.206);
        noon=lerp(noon,float3(.682,.788,.851),.19);
    }
    float3 sky=morning*a+noon*b+dusk*c+night*d;
    sky+=a*dawnG*float3(.203,.078,.019)+c*setG*float3(.19,.092,-.007)+d*moonG*float3(.184,.209,.214);
    float ref=desert?.852:steppe?.788:grain?.85:pond?.909:village?.836:.901;
    float textureGain=steppe?1.1:(grain||village)?.94:.72;
    sky+=(value-ref)*textureGain*(1-.51*d);
    sky+=(fume-.474)*(.261-.113*d);
    float cover=region.r;
    if(!steppe)cover*=smoothstep(.441,.806,value);
    else cover*=smoothstep(.16,.59,value);
    float cloudPass=saturate(.97-max(fume-.46,0)*.6);
    if(steppe)cloudPass*=smoothstep(.47,.817,value);
    if(snow)cloudPass*=.52;
    float star=(1-smoothstep(.3,1.,alt))*(1-smoothstep(.39,.70,fume));
    sky+=glimmer(p,t)*star*d*(snow?.09:1.);
    float3 lunar=float3(.996,.994,.916)+.214*(clouds((p-moon)/147)-.49);
    float mr=(village?47:37)*scale,sr=(desert?58:44)*scale;
    sky+=pulse((p-moon)/(mr*1.6))*.135*d;
    sky=lerp(sky,lunar,d*disc(p-moon,mr)*cloudPass);
    sky=lerp(sky,float3(1,.974,.814),a*disc(p-dawn,36*scale)*cloudPass);
    sky=lerp(sky,float3(1,.905,.512)-float3(0,.15,.187)*saturate((p.y-setting.y)/sr),
             c*disc(p-setting,sr)*cloudPass);
    float3 haze=a*float3(1,.959,.845)+b*float3(.944,.943,.925)+c*float3(1,.717,.551)+d*float3(.331,.476,.64);
    float ribbon=veil(p,t*(steppe?2.01:1.07));
    float wisps=smoothstep(.395,.79,fume+.164*ribbon)*smoothstep(.015,.645,alt);
    sky=lerp(sky,haze,(snow?.38:.165)*wisps);
    float3 col=lerp(grey,sky,cover);
    float band=pulse(float2(0,(p.y-pos.y-(pond?83:70))/(snow?184:82)))*high;
    col=lerp(col,haze,band*ribbon*(.377*a+.081*b+.16*c+.19*d));
    float lamp=(.12*a+.72*c+.977*d)*(.958+.023*sin(3.06*t)+.013*cos(4.24*t));
    if(desert){
        float smoke=beacon(p,t);
        float3 smokeCol=lerp(float3(.178,.142,.151),float3(.391,.421,.498),d);
        col=lerp(col,smokeCol,smoke*(.78-.22*d));
        float sand=clouds(p/float2(508,48)-float2(.039,.005)*t);
        float sweep=smoothstep(.403,.772,sand)*pulse((p-float2(785,636))/float2(849,158));
        col=lerp(col,haze,.174*sweep*(1-region.g)*high);
    }
    if(snow){
        float veilA=clouds(p/float2(807,174)+float2(.027,-.008)*t);
        float veilB=clouds(p/float2(482,135)+float2(.036,-.011)*t);
        float fog=pulse((p-float2(575,685))/float2(541,185))*smoothstep(.292,.699,veilA*.64+veilB*.36);
        col=lerp(col,haze,fog*.56);
        float flurry=clouds(float2((p.x+.85*p.y+t*104)/483,(p.y-.41*p.x-t*122)/56));
        col=lerp(col,haze,.123*smoothstep(.44,.81,flurry));
    }
    if(steppe){
        float blaze=pulse((p-float2(128,476))/float2(131,11));
        float flicker=.63+.28*sin(t*3.73+p.x*.123)+.165*sin(t*7.92+p.x*.39);
        float heat=smoothstep(.06,.31,src.r-src.b);
        col+=blaze*(.17+heat)*(.83+d*.57)*flicker*float3(1,.381,.077);
        float dust=clouds(p/float2(183,68)-float2(.067,-.013)*t);
        float plume=pulse((p-float2(1223,509))/float2(55,18))+pulse((p-float2(1396,500))/float2(61,19))
                   +pulse((p-float2(1571,501))/float2(65,12));
        col=lerp(col,haze,.73*plume*high*smoothstep(.362,.74,dust));
        col=lerp(col,haze,.127*band*veil(p+87,-t*3));
    }
    // Fresnel highlights respond to two wind-driven wave spectra. The paint,
    // boat and banks stay registered to the original pixel grid.
    [branch] if((desert||pond)&&region.g>.001){
        float deep=saturate((p.y-(pond?397:456))/(pond?542:460));
        float n=clouds(p/float2(221,33)+float2(-.015,-.059)*t);
        float n2=clouds(p/float2(119,18)+float2(.039,-.119)*t);
        float w=.56*sin(p.y*.811+p.x*.05-t*2.19+11*n)+.44*sin(p.y*1.34-p.x*.061-t*3.21+8*n2);
        float cap=.42*n+.36*n2+.36*w;
        float x=a*dawn.x+b*pos.x+c*setting.x+d*moon.x;
        float ray=exp2(-sq((p.x-x+28*w)/(53+116*deep)));
        float wake=0;
        if(pond){
            wake=ring(p-float2(1299,410),fmod(t+.92,3.49),17)
                +ring(p-float2(1133,447),fmod(t+1.6,6.82),19)
                +ring(p-float2(718,667),fmod(t+4.3,8.91),20)
                +ring(p-float2(871,786),fmod(t,11.5),24);
        }
        float3 reflection=a*glowMorning+b*float3(.76,.872,.913)+c*glowDusk+d*glowNight;
        float crest=smoothstep(.591,.93,cap),sparkle=smoothstep(.73,.982,cap);
        float lit=(.061+.22*ray)*w+(.26+.19*d)*crest+ray*(.095+.71*crest)+.24*sparkle;
        col+=reflection*region.g*(.205+.68*deep)*(lit+.25*wake);
    }
    if(pond||grain||village){
        float halo=0;
        if(pond)halo=pulse((p-float2(612,208))/33)+pulse((p-float2(462,209))/19);
        if(grain)halo=pulse((p-float2(274,364))/29)+pulse((p-float2(355,364))/28);
        if(village){
            halo=.81*pulse((p-float2(1648,500))/float2(70,93));
            halo+=.65*pulse((p-float2(182,469))/19)+.54*pulse((p-float2(386,490))/18);
        }
        col+=halo*lamp*float3(.235,.102,.022);
        col=lerp(col,float3(1,.691,.298),lamp*region.b*(.6+.4*smoothstep(.15,.63,value)));
        if(pond){
            float openWater=pulse((p-float2(961,438))/float2(562,206));
            float shade=clouds(p/float2(472,88)-float2(.016,.011)*t);
            col+=openWater*high*(shade-.5)*.147*float3(.84,1,.732)*(1-.63*d);
        }
    }
    [branch] if((steppe||grain||village)&&region.g>.001){
        float wind=clouds(p/float2(516,114)-float2(.055,.012)*t);
        float shafts=clouds(p/float2(119,63)-float2(.121,.012)*t);
        float phase=p.x*.012-p.y*.026-t*1.85+wind*4.7;
        float gust=.52*sin(phase)+.19*sin(phase*1.72+.005*p.y+.72*t)+.7*(shafts-.5);
        float strength=region.g*high;
        float3 tintSun=lerp(float3(1,.861,.553),glowNight,d);
        if(village){
            float flowers=smoothstep(.52,.96,value);
            float glow=exp2(-sq((p.x-moon.x+243*sin(p.y*.009))/(343+189*wind)));
            col+=strength*glowNight*(flowers*(.21+.268*glow+.062*gust)*d+.065*gust);
        }else{
            col*=1+strength*(wind-.5)*.235;
            col+=strength*tintSun*(.079*gust+.061*smoothstep(.251,.81,gust))*(1-.55*d);
        }
    }
    float2 edge=(f.uv-.5)*1.51;
    col*=1-dot(edge,edge)*(.069+.079*c+.134*d);
    col+=(h(f.pos.xy)-.5)/376.;
    return float4(saturate(col),1);
}
