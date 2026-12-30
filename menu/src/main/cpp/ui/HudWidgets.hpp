#pragma once
struct Spring {
    float value, velocity = 0;
    float run(float target) {
        float d = value - target, b = (velocity + 8.7f * d) / 8, c = cosf(8 * dt), s = sinf(8 * dt),
              e = expf(-8.7f * dt), a = d * c + b * s;
        velocity = e * (-8.7f * a + 8 * (-d * s + b * c));
        return value = target + e * a;
    }
};
S rowText(Row& r) {
    S s = translated(r.name);
    if (hud->items[10].v)
        for (auto& it : r.items)
            if (it.type == 2) {
                s += "  " + translated(it.options[int(it.v)]);
                break;
            }
    if (hud->items[9].v && !hud->items[4].v)
        for (char& c : s)
            c = char(tolower((unsigned char)c));
    return s;
}
struct PartyRegion {int slot;uint64_t guid;uint32_t config;float x,y,w,h;};
vector<PartyRegion> partyRegions;
int visibleTeamSlots=0,visibleEnemyCount=0;bool visibleEnemyInfo=false;
vector<AuraTarget::View> auraHudTargets(){
    bool first=false,second=false;
    for(auto& row:panels[0].rows){if(row.id=="Aura 1")first=row.on;if(row.id=="Aura 2")second=row.on;}
    auto targets=AuraTarget::snapshot(first,second);
    static vector<pair<uint32_t,uint32_t>> previous;static double since=0;
    vector<pair<uint32_t,uint32_t>> ids;for(const auto& value:targets)ids.emplace_back(value.runtime,value.config);
    if(ids!=previous){previous=ids;since=T;}
    return AuraTarget::page(targets,max(0.,double(T)-since));
}
void auraEnemyCard(const AuraTarget::View& target,float x,float y,float visibility){
    int theme=int(gui->items[1].v);bool light=theme==1&&gui->items[2].v==0;
    C bg=theme==2?0x101314:light?0xeaf0ff:head,txt=light?0x2a344a:fg;
    C ac=theme==2?0x3a85e2:theme==1?(light?0x648fe8:0x9747ff):accent;
    auto* previousFont=font;font=theme==2?rock:theme==1?product:google;
    rect(x,y+2,194,62,0,7,.16f);rect(x,y,194,62,bg,7,.91f);
    rect(x+7,y+7,34,34,light?0xd4ddec:0x282c39,5);
    if(!portraitUI(target.resource,false,target.config,x+8,y+8,32,32))label(x+24,y+23,"?",15,ac,1,.5f);
    auto* portrait=findPortrait(target.resource,false,target.config);
    S name=portrait?S(portrait->key):!target.fallback.empty()?target.fallback:!target.resource.empty()?target.resource:"Enemy";
    clip(x+47,y+3,141,16);label(x+47,y+11,name,8.5f,txt);pop();
    char info[96];snprintf(info,sizeof info,"HP %.0f / %.0f",target.health,target.maximum);label(x+47,y+25,info,8,txt);
    snprintf(info,sizeof info,"%.1fm  ID:%u",target.distance,target.config);label(x+47,y+38,info,7.5f,txt,.75f);
    static map<pair<uint32_t,uint32_t>,float> fills;
    auto key=make_pair(target.runtime,target.config);if(fills.size()>64)fills.clear();
    if(!fills.count(key))fills[key]=target.fraction();
    float health=hud->items[8].v?ease(fills[key],target.fraction(),12):target.fraction();
    rect(x+7,y+49,180,5,txt,2,.12f);C bar=hud->items[6].v?ac:blend(0xe34848,0x62dd84,health);rect(x+7,y+49,180*health,5,bar,2);
    if(hud->items[7].v)dl->AddRect(pt(x,y),pt(x+194,y+62),color(ac,.65f),7*z,0,z);
    font=previousFont;alpha=visibility;
}
void widget(int i, Box& b, float x, float y, float v) {
    if(i==5){drawMusicWidget(b,x,y,v);return;}
    auto& opt = hud->items;
    if(i==0||i==3){frost(x,y,b.w,b.h,i==0?8.5f:7.f);rect(x,y,b.w,b.h,0x10131c,7,.82f);}
    if (i == 0) {
        clip(x, y, b.w, b.h);
        float X = x + 9;
        font = bold;
        for (int k = 0; k < 4; k++) {
            S val = k == 0   ? islandBrand
                    : k == 1 ? "Player"
                    : k == 2 ? "singleplayer"
                             : to_string(int(ImGui::GetIO().Framerate)) + " fps";
            C col = k ? 0xe4e1e6 : 0xbbc3ff;
            islandSymbol(k, X, y + 6.25, col);
            label(X + 14, y + 11.5, val, 8, col);
            X += width(val, 8) + 14;
            if (k < 3) {
                label(X + 1.25, y + 11.5, "  ·  ", 8);
                X += 2 + width("  ·  ", 8);
            }
        }
        font = google;
        pop();
    } else if (i == 1) {
        font = opt[4].v ? bold : google;
        vector<Row*> rows;
        for (auto& p : panels)
            for (auto& r : p.rows)
                if (r.active > .01f && &r != hud && &r != gui)
                    rows.push_back(&r);
        sort(rows.begin(), rows.end(),
             [](Row* a, Row* b) { return width(rowText(*a), 9) > width(rowText(*b), 9); });
        float Y = y;
        for (auto r : rows) {
            if (Y > H - 12)
                break;
            S s = rowText(*r);
            float w = width(s, 9) + 12, X = x + b.w - w * r->active;
            alpha = v * r->active;
            bool op = opt[4].v;
            if (opt[11].v)
                rect(X, Y, w, 12, 0x080910, 0, .6);
            if (op ? opt[13].v : opt[5].v != 2)
                rect(X + ((op || opt[5].v) ? w - 1 : 0), Y, 1, 12, accent);
            if (op && opt[12].v)
                label(X + 6, Y + 7, s, 9, 0, .55);
            label(X + 5, Y + 6, s, 9, blend(accent, 0xffffff, .24f + .2f * sin(T * 2 - Y * .04f)));
            Y += 12 * r->active;
        }
        b.h = max(15.f, Y - y);
        font = google;
    } else if(i==3) {
        visibleTeamSlots=0;
        bool fresh=EntityDrawing::fresh(liveHudSnapshot,EntityDrawing::now())&&liveHudSnapshot.teamReady;
        label(x+7,y+9,"Team",9,fg);
        for(int slot=0;slot<4;slot++){
            const auto& member=liveHudSnapshot.team[slot];
            if(fresh&&member.config)visibleTeamSlots++;
            float left=x+7+slot*42,top=y+18;
            rect(left,top,36,34,member.active&&fresh?accent:0x282c39,5,member.active&&fresh?.5f:.8f);
            bool shown=fresh&&member.config&&portraitUI(member.icon,true,member.config,left+1,top+1,34,32);
            if(!shown)label(left+18,top+17,fresh&&member.config?to_string(member.config):to_string(slot+1),fresh&&member.config?5.5f:9,fg,.65f,.5f);
            if(fresh&&member.config&&member.guid&&!menu&&!edit&&opacity<.01f&&!demoScene)
                partyRegions.push_back({slot,member.guid,member.config,left*scale,top*scale,36*scale,34*scale});
            if(fresh&&member.active)dl->AddRect(pt(left,top),pt(left+36,top+34),color(accent),5*z,0,1.2f*z);
        }
    } else if(i==4) {
        auto targets=auraHudTargets();visibleEnemyCount=int(targets.size());visibleEnemyInfo=!targets.empty();
        if(targets.empty()){
            if(edit){rect(x,y,194,62,head,7,.85f);label(x+9,y+15,"Aura Targets",9,fg);label(x+9,y+37,"No active aura targets",8,fg,.6f);}
            return;
        }
        float factor=min(1.f,min(max(1.f,W-4)/194.f,max(1.f,H-4)/(targets.size()*68.f-6)));
        float left=clamp(x,2.f,max(2.f,W-194*factor-2)),top=clamp(y,2.f,max(2.f,H-(targets.size()*68.f-6)*factor-2));
        float oldZ=z;z*=factor;
        for(size_t index=0;index<targets.size();++index){
            float X=cx+(left-cx)/factor,Y=cy+(top+index*68*factor-cy)/factor;
            auraEnemyCard(targets[index],X,Y,v);
        }
        z=oldZ;
    }
}
