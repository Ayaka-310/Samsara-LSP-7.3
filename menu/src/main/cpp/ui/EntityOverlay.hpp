#pragma once
#include "../entity/EntitySnapshot.hpp"
int drawnEntityLabels=0, drawnEntityLines=0;
int drawnEntityTheme=-1;
float drawnEntityTextSize=0;
void drawEntityOverlay() {
    drawnEntityLabels=drawnEntityLines=0;
    auto notice=EntityDrawing::takeSwitchNotice();if(!notice.empty())message(notice);
    auto glowNotice=EntityDrawing::takeGlowNotice();if(!glowNotice.empty())message(glowNotice);
    if(entityGlow){
        auto& items=entityGlow->items;
        EntityDrawing::GlowOptions glow;
        glow.enabled=entityGlow->on&&!demoScene;glow.characters=items[0].v;glow.monsters=items[1].v;glow.self=items[2].v;
        glow.color=int(items[3].v);glow.width=items[4].v;glow.radius=items[5].v;glow.strength=items[6].v;
        glow.range=items[7].v;glow.limit=int(items[8].v);glow.height=ImGui::GetIO().DisplaySize.y;glow.density=screenDensity;
        EntityDrawing::configureGlow(glow);if(glow.enabled)EntityDrawing::start();
    }
    bool liveTeam=hud&&hud->on&&hud->items[2].v&&!demoScene;
    bool liveTarget=false;
    EntityDrawing::configureHud(liveTeam,liveTarget);
    if(liveTeam||liveTarget)EntityDrawing::start();
    bool capeActive=cape&&cape->on&&!demoScene;
    if(cape)EntityDrawing::configureCape(capeActive,int(cape->items[0].v),cape->items[1].v,cape->items[2].v,cape->items[3].v!=0);
    if(capeActive)EntityDrawing::start();
    if (!entityDrawing) return;
    bool active=entityDrawing->on&&!demoScene;
    EntityDrawing::configure(active,entityDrawing->items[0].v);
    auto data=EntityDrawing::snapshot();
    liveHudSnapshot=data;
    if (!entityDrawing->on) return;
    if (active) EntityDrawing::start();
    auto viewport=ImGui::GetIO().DisplaySize;
    if(viewport.x<=0||viewport.y<=0||!zhFace)return;
    float density=clamp(screenDensity,.5f,6.f);
    int theme=style();
    float size=clamp(entityDrawing->items[6].v,8.f,22.f)/12.f*8.3f*scale;
    drawnEntityTheme=theme;drawnEntityTextSize=size;
    auto* draw=ImGui::GetBackgroundDrawList();
    ImFont* savedFont=font;
    font=theme==2?rock:theme==1?product:google;
    C background=theme==2?0x101314:theme==1?(glass()?0xeaf0ff:0x1b1c23):head;
    C textColor=theme==2?0xedf3f5:theme==1?(glass()?0x2a344a:0xffffff):fg;
    C themeAccent=theme==2?0x3a85e2:theme==1?(glass()?0x648fe8:0x9747ff):accent;
    float visibility=menu?.38f:1.f;
    float radius=(theme==2?3:theme==1?7:5)*scale;
    auto rgba=[&](C c,float a){return IM_COL32((c>>16)&255,(c>>8)&255,c&255,int(clamp(a*visibility,0.f,1.f)*255));};
    auto box=[&](S title,S details,ImVec2 anchor) {
        auto* face=textFace(title);auto* detailFace=textFace(details);
        float padding=6*scale,subSize=size*.8f;
        auto measured=face->CalcTextSizeA(size,100000,0,title.c_str());
        auto sub=detailFace->CalcTextSizeA(subSize,100000,0,details.c_str());
        float available=max(1.f,viewport.x-2*padding-8*scale);
        float fitted=min(1.f,available/max(1.f,max(measured.x,sub.x)));
        float fs=size*fitted,ds=subSize*fitted;
        measured=face->CalcTextSizeA(fs,100000,0,title.c_str());
        sub=detailFace->CalcTextSizeA(ds,100000,0,details.c_str());
        float w=max(measured.x+5*scale,sub.x)+2*padding,h=measured.y+2*padding+(details.empty()?0:sub.y+3*scale);
        float x=clamp(anchor.x-w*.5f,2*scale,max(2*scale,viewport.x-w-2*scale));
        float y=clamp(anchor.y,2*scale,max(2*scale,viewport.y-h-2*scale));
        if(hud&&hud->on&&hud->items[0].v){
            auto& island=widgets[0];
            if(x<(island.x+island.w)*scale&&x+w>island.x*scale&&y<(island.y+island.h)*scale&&y+h>island.y*scale)
                y=min(viewport.y-h,(island.y+island.h)*scale+5*scale);
        }
        draw->AddRectFilled(V(x,y+2*scale),V(x+w,y+h+2*scale),rgba(0,.15f),radius);
        draw->AddRectFilled(V(x,y),V(x+w,y+h),rgba(background,.9f),radius);
        draw->AddRect(V(x,y),V(x+w,y+h),rgba(themeAccent,.24f),radius,0,max(1.f,.6f*scale));
        draw->AddCircleFilled(V(x+padding,y+padding+measured.y*.5f),1.5f*scale,rgba(themeAccent,.95f));
        draw->AddText(face,fs,V(x+padding+5*scale,y+padding),rgba(textColor,.96f),title.c_str());
        if(!details.empty())draw->AddText(detailFace,ds,V(x+padding,y+padding+measured.y+3*scale),rgba(textColor,.58f),details.c_str());
    };
    bool fresh=EntityDrawing::fresh(data,EntityDrawing::now());
    float top=12*density;
    // Keep the live counter beneath a centered dynamic island.
    if(hud&&hud->on&&hud->items[0].v&&widgets[0].x*scale<viewport.x*.5f&&
       (widgets[0].x+widgets[0].w)*scale>viewport.x*.5f)
        top=max(top,(widgets[0].y+widgets[0].h)*scale+6*density);
    if(entityDrawing->items[3].v) {
        S text;
        if(demoScene)text="Entity Drawing: available inside game";
        else if(fresh)text=(chinese?u8"角色: ":"Characters: ")+to_string(data.characters)+
                          (chinese?u8"  其他: ":"  Others: ")+to_string(data.others);
        else text=data.ready?"Waiting for fresh entity data":data.status;
        box(text,"",V(viewport.x*.5f,top));
    }
    if(!fresh||demoScene){font=savedFont;return;}
    ImVec2 source=V(viewport.x*.5f,top+size+6*density);
    for(const auto& e:data.entities) {
        if(!(e.character?entityDrawing->items[4].v:entityDrawing->items[5].v)||
           !EntityDrawing::finite(e.screen)||e.screen.z<=.01f||e.screen.x<0||e.screen.x>1||e.screen.y<0||e.screen.y>1||
           !isfinite(e.distance)||e.distance<0||e.distance>entityDrawing->items[0].v)continue;
        ImVec2 target=V(e.screen.x*viewport.x,e.screen.y*viewport.y);
        if(entityDrawing->items[1].v){draw->AddLine(source,target,rgba(themeAccent,.32f),max(1.f,.65f*scale));drawnEntityLines++;}
        if(entityDrawing->items[2].v){
            char details[96];snprintf(details,sizeof details,"%.1fm  ·  ID %u  ·  %d",e.distance,e.config,e.type);
            box(e.name,details,target);drawnEntityLabels++;
        }
    }
    font=savedFont;
}
