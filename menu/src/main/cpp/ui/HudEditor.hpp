#pragma once
void drawHUD() {
    musicRegions.clear();partyRegions.clear();visibleTeamSlots=0;visibleEnemyInfo=false;visibleEnemyCount=0;
    static float visibility[6] = {};
    while (!notices.empty() && T - notices.front().born >= notices.front().life)
        notices.erase(notices.begin());
    if (edit) {
        rect(0, 0, W, H, 0x080c1e, 0, .35);
        label(cx, H - 48, "Drag widgets | Volume Up: Menu | Volume Down: Hide", 10, 0xffffff, 1, .5);
    }
    for (int i = 0; i < 6; i++) {
        static constexpr int option[]={0,1,-1,2,3,14};
        if(option[i]<0)continue;
        auto& b = widgets[i];
        auto& s = hud->items[option[i]];
        if(i==3){b.w=176;b.h=58;}
        if(i==4){b.w=194;b.h=62;}
        if(i==5){b.w=236;b.h=128;}
        float v = ease(visibility[i], edit || (hud->on && s.v), 15);
        if (v < .005f)
            continue;
        alpha = v;
        if (i == 0) {
            font = bold;
            float idle = 77.5f + 3 * (2 + width("  ·  ", 8)) + width(islandBrand, 8) + width("Player", 8) +
                         width("singleplayer", 8) + width(to_string(int(ImGui::GetIO().Framerate)) + " fps", 8);
            font = google;
            if(islandAnchorX<0){islandAnchorX=(b.x+b.w*.5f)/W;islandAnchorY=b.y*scale/screenDensity;}
            b.w=min(idle,max(1.f,W-2)); b.h=23;
            b.x=islandAnchorX*W-b.w*.5f;
            b.y=islandAnchorY*screenDensity/scale;
            islandVisibility=v;
        }
        b.x = clamp(b.x, 0.f, W - b.w);
        b.y = clamp(b.y, 0.f, H - b.h);
        if (edit && (hit(b.x, b.y, b.w, b.h) || drag == i + 10)) {
            grab(i + 10, b.x, b.y, b.w, b.h);
            if(i==0&&drag==10){islandAnchorX=(b.x+b.w*.5f)/W;islandAnchorY=b.y*scale/screenDensity;}
            if (click(1))
                s.v = !s.v;
        }
        float x = b.x, y = b.y + (1 - v) * 9;
        if (edit) {
            dl->AddRect(pt(x - 2, y - 2), pt(x + b.w + 2, y + b.h + 2), color(s.v ? accent : 0xff8679),
                        4 * z, 1.2f * z);
            label(x, y < 16 ? y + b.h + 9 : y - 10, s.name + (s.v ? "" : "   (off)"), 8);
        }
        if(i!=0)widget(i, b, x, y, v);
    }
    alpha = 1;
}

int islandFinalVertex=0;
void drawPinnedIsland() {
    auto* previous=dl;auto* previousFont=font;float previousAlpha=alpha,previousZ=z;
    dl=ImGui::GetForegroundDrawList();z=scale;alpha=1;
    float noticeY=8;
    for(auto& n:notices){
        float w=min(W*.4f,width(n.text,8)+16),a=clamp(min(T-n.born,n.life-(T-n.born))*5,0.f,1.f);
        rect(W-w-8,noticeY,w,22,0x171922,5,a*.9f);
        clip(W-w-8,noticeY,w,22);label(W-w,noticeY+11,n.text,8,fg,a);pop();noticeY+=26;
    }
    if(islandVisibility>.005f&&(edit||(hud&&hud->on&&hud->items[0].v))){
        alpha=islandVisibility;
        auto& b=widgets[0];widget(0,b,b.x,b.y,islandVisibility);
    }
    islandFinalVertex=dl->VtxBuffer.Size;
    dl=previous;font=previousFont;alpha=previousAlpha;z=previousZ;
}
struct PinnedIslandPass {~PinnedIslandPass(){drawPinnedIsland();}};
