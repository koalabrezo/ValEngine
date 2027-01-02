// Native Hunter widgets: additive RGB overlays and multiplicative transmittance shadows.
static void drawNativeSovaFury(GameHud& hud,const Sova& s){
    if(s.visualSlot()!=AbilityX)return;
    auto& art=hud.art;const float w=art.width(),cx=w*.5f,cy=540.f;
    const float wind=std::clamp(s.furyWindFraction(),0.f,1.f);
    const float remaining=std::clamp(s.furyRemainingFraction(),0.f,1.f);
    const float intro=s.furyHudAge(), fire=s.furyHudFireAge();
    const float outro=s.furyHudOutroAlpha();
    const auto ramp=[](float t,float a,float b){return std::clamp((t-a)/(b-a),0.f,1.f);};
    const auto image=[&](const char* key,float x,float y,float a,float b,HudColor c,bool shadow=false){
        std::string texture=std::string("sova:fury:")+key;c.a*=outro;
        art.hunterMaterial(texture.c_str(),{x,y},{a,b},c,false,shadow);
        art.hunterMaterial(texture.c_str(),{w-x-a,y},{a,b},c,true,shadow);
    };
    const float p=ramp(intro,.3f,.6f),m=ramp(intro,.6f,.85f),sh=ramp(intro,.6f,.8f);
    const float fireTint=fire>=0?ramp(fire,0,.5f):0.f;
    const HudColor light{1-fireTint,1-fireTint,1,1};
    const float fb=fire>=0?1-ramp(fire,.5f,1):1.f;
    image("ShadowOverlayQuad",cx-348-185,0,185,158,{1,1,1,sh*fb},true);
    image("OverlayQuad",cx-548,-137.564f*(1-p),548,243,light.faded(.5f*p*fb));
    image("ShadowLL",0,cy-238,221,162,{1,1,1,ramp(intro,.6f,1.2f)*fb},true);
    image("OverlayLL",-176.147f*(1-p),cy-256-124.354f*(1-p),300,202,light.faded(.3194f*p*fb));
    image("OverlayMM",cx-318-94.326f*(1-m),cy-237-46.211f*(1-m),176,146,
          light.faded(ramp(intro,.6f,1.2f)*fb*(wind>0?1-ramp(wind,0,.5f):1)));
    image("OverlayArrow",cx-20,210,20,44,light.faded(sh*fb));
    const float base=ramp(intro,.6f,.9f);
    image("OverlayLMS",212,cy-110,188,158,{1,1,1,.3194f*base*(1-ramp(wind,0,.5f))*(fire>=0?0.f:1.f)});
    const float c=wind>0?wind:fire>=0?1.f:0.f;
    if(c>0){
        const float fade=fire>=0?1-ramp(fire,0,.6f):1;
        const HudColor blue{0,.0032f+(.12f-.0032f)*c,.026f+(.974f)*c,c*fade};
        image("ShadowLM",224,cy-74,406,196,{1,1,1,c*fade},true);
        image("OverlayLM",213,cy-110,596,240,blue);
        image("OverlayML",cx-552,cy-444,324,296,blue);
        const auto charge=[&](float at,float end,float flash,float up,float off){
            if(fire>=0)return 1-ramp(fire,0,off);
            if(wind<end)return ramp(wind,at,end);
            if(wind<flash)return 1-ramp(wind,end,flash);
            return ramp(wind,flash,up);
        };
        image("Charge1",430,cy-28,204,118,{.3144f,.2917f,1,charge(.15f,.3f,.32f,.34f,.8f)});
        image("Charge2",394,cy-42,212,118,{1,1,1,charge(.3f,.45f,.47f,.49f,.7f)});
        image("Charge3",380,cy-62,190,128,{1,1,1,charge(.45f,.6f,.62f,.64f,.6f)});
        image("Charge4",331,cy-85,188,132,{1,1,1,charge(.6f,.75f,.77f,.79f,.4f)});
        image("Charge5",249,cy-120,202,136,{1,1,1,charge(.75f,.9f,.92f,.94f,.25f)});
    }
    art.image("sova:fury:reticle",{cx-32,cy-32},{64,64},{1,1,1,outro});
    const float title=ramp(intro,.4f,.7f)*outro;
    art.centered(HudArt::Regular,16,{cx,186.3982f},"TIME",{.0476f,.1333f,.3685f,title},{0,0,0,.3f*title},1.25f);
    const float meter=ramp(intro,0,.4f)*outro;
    art.hunterMaterial("sova:fury:MeterBacking",{cx-67,193+11},{134,62},{1,1,1,.5f*meter},false,true);
    const float u=art.unit();auto* list=art.list();
    list->PushClipRect({(cx-45)*u,193*u},{(cx-45+90*remaining)*u,255*u},true);
    art.hunterMaterial("sova:fury:MeterFill",{cx-45,193},{90,62},remaining<.15f?HudColor{1,0,0,meter}:HudColor{0,.3325f,1,meter});
    list->PopClipRect();
    art.centered(HudArt::Regular,10,{cx,242.9443f},"[ PRESS AGAIN TO CANCEL ]",{1,1,1,.5f*title});
}
static void drawSovaDroneHit(GameHud& hud,const Sova& s){
    if(s.droneHitConfirm()>0)hud.art.centered(HudArt::Regular,16,{hud.art.width()*.5f,390},"TARGET HIT",{1,1,1,.9f});
}
