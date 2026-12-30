#pragma once
struct QuickRegion { Row* row; float x, y, w, h; };
vector<QuickRegion> quickRegions;
Row* quickSelected = nullptr;
float quickOriginX, quickOriginY,quickWidthDP=72,quickHeightDP=24;
bool quickMoved = false;

void drawQuickSwitches() {
    quickRegions.clear();
    if (edit) return;
    auto* previousList=dl;
    dl=ImGui::GetForegroundDrawList();
    transform(1);
    alpha = 1;
    font = google;
    int count = 0;
    static map<Row*,bool> previous;
    for (auto& panel : panels) for (auto& row : panel.rows) {
        if(&row==watermark)continue;
        if (row.items.empty() || row.items.back().name != "Screen Shortcut") continue;
        bool active=row.items.back().v!=0;
        auto old=previous.find(&row);
        if(active&&old!=previous.end()&&!old->second){
            row.quickX=row.quickY=-1;
            message("Shortcut shown at right; hide menu to use",1);
        }
        previous[&row]=active;
        if(!active)continue;
        float unit = screenDensity / scale;
        S title=translated(row.name);
        if(!chinese){S compact;for(unsigned char c:title)if(c!=' ')compact+=char(tolower(c));title=compact;}
        float widthDP=clamp(width(title,9*unit)/unit+18,44.f,96.f);
        const float w=widthDP*unit,h=24*unit;
        if (row.quickX < 0 || row.quickY < 0) {
            int capacity = max(1, int((H - 100 * unit) / (28 * unit)));
            row.quickX = max(2.f, W / unit - widthDP - 6 - (count / capacity) * 100.f);
            row.quickY = 60 + (count % capacity) * 28.f;
        }
        row.quickX = clamp(row.quickX, 2.f, max(2.f, W / unit - widthDP - 2));
        row.quickY = clamp(row.quickY, 2.f, max(2.f, H / unit - 26));
        float x = row.quickX * unit, y = row.quickY * unit;
        float radius=h*.48f;
        rect(x,y+unit,w,h,0, radius,.12f);
        rect(x,y,w,h,row.on?0x3b4049:0x2c3038,radius,row.on?.88f:.7f);
        outline(x,y,w,h,0xffffff,radius,row.on?.16f:.07f);
        clip(x+6*unit,y,w-12*unit,h);
        label(x+w*.5f,y+h*.5f,title,9*unit,row.on?0xe7e9ee:0x9ca2ad,1,.5f);
        pop();
        if(!menu&&opacity<.01f)quickRegions.push_back({&row, x * scale, y * scale, w * scale, h * scale});
        ++count;
    }
    dl=previousList;
}
void quickTouch(int action, float x, float y, float dx, float dy) {
    if (action == 0) {
        quickSelected = nullptr; quickMoved = false;
        for (auto it = quickRegions.rbegin(); it != quickRegions.rend(); ++it)
            if (x >= it->x && x < it->x + it->w && y >= it->y && y < it->y + it->h) {
                quickSelected = it->row;
                quickOriginX = quickSelected->quickX; quickOriginY = quickSelected->quickY;
                quickWidthDP=it->w/screenDensity;quickHeightDP=it->h/screenDensity;
                break;
            }
    } else if (action == 1 && quickSelected) {
        quickMoved = true;
        quickSelected->quickX = clamp(quickOriginX + dx / screenDensity, 2.f, max(2.f, W * scale / screenDensity - quickWidthDP - 2));
        quickSelected->quickY = clamp(quickOriginY + dy / screenDensity, 2.f, max(2.f, H * scale / screenDensity - quickHeightDP - 2));
    } else if (action == 2 || action == 3) {
        if (quickSelected && action == 2 && !quickMoved) toggle(*quickSelected);
        quickSelected = nullptr;
        saveConfiguration();
    }
}



int partySelected=-1;
PartyRegion selectedParty{};
bool partyMoved=false;
double partyPressed=0;
bool partyTouch(int action,float x,float y,float dx,float dy){
    if(action==0){
        partySelected=-1;partyMoved=false;
        if(menu||edit)return false;
        for(const auto& region:partyRegions)if(x>=region.x&&x<region.x+region.w&&y>=region.y&&y<region.y+region.h){
            selectedParty=region;partySelected=region.slot;partyPressed=EntityDrawing::now();return true;
        }
        return false;
    }
    if(partySelected<0)return false;
    if(action==1)partyMoved=true;
    if(action==2||action==3){
        if(action==2&&!partyMoved&&!menu&&!edit&&EntityDrawing::now()-partyPressed<.6&&std::hypot(dx,dy)<8*screenDensity){
            bool valid=EntityDrawing::fresh(liveHudSnapshot,EntityDrawing::now())&&liveHudSnapshot.teamReady&&
                liveHudSnapshot.team[partySelected].guid==selectedParty.guid;
            if(valid&&liveHudSnapshot.team[partySelected].active){partySelected=-1;return true;}
            if(!valid||!EntityDrawing::requestSwitch(partySelected,selectedParty.guid,selectedParty.config))message("Cannot switch character now");
        }
        partySelected=-1;
    }
    return true;
}
void shortcutTouch(int action,float x,float y,float dx,float dy){
    if(editorTouch(action,x,y,dx,dy))return;
    if(action==0){
        partySelected=-1;quickSelected=nullptr;musicSelected=-1;
        for(const auto& region:quickRegions)if(x>=region.x&&x<region.x+region.w&&y>=region.y&&y<region.y+region.h){quickTouch(action,x,y,dx,dy);return;}
    }
    if(musicTouch(action,x,y,dx,dy))return;
    if(!partyTouch(action,x,y,dx,dy))quickTouch(action,x,y,dx,dy);
}
