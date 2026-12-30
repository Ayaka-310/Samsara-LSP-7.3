#pragma once
struct LayoutMemory {
    struct Key {float width,height,density,requested;bool operator==(const Key& other)const{return width==other.width&&height==other.height&&density==other.density&&requested==other.requested;}};
    struct Popup {Row* row;float x,y;};
    struct Saved {
        Key key;float w,h;
        array<ImVec2,5> columns;array<ImVec2,6> hud;
        array<ImVec2,3> offsets;
        vector<pair<Row*,ImVec2>> shortcuts;
        vector<Popup> popups;
    };
    vector<Saved> saved;
    Key previous{};float oldW=0,oldH=0;bool ready=false;
    Saved capture(){
        Saved value;value.key=previous;value.w=oldW;value.h=oldH;
        for(int i=0;i<5;i++)value.columns[i]=V(panels[i].x,panels[i].y);
        for(int i=0;i<6;i++)value.hud[i]=V(widgets[i].x,widgets[i].y);
        for(int i=0;i<3;i++)value.offsets[i]=V(offsetX[i],offsetY[i]);
        for(auto& panel:panels)for(auto& row:panel.rows)value.shortcuts.push_back({&row,V(row.quickX,row.quickY)});
        for(auto& window:windows)value.popups.push_back({window.r,window.x,window.y});
        return value;
    }
    void remember(){
        if(!ready)return;auto value=capture();
        auto found=find_if(saved.begin(),saved.end(),[&](const Saved& item){return item.key==previous;});
        if(found!=saved.end())*found=std::move(value);
        else{if(saved.size()>=12)saved.erase(saved.begin()+1);saved.push_back(std::move(value));}
    }
    static float project(float value,float before,float after){return before>1?value*after/before:value;}
    void apply(Key key,float w,float h){
        if(!ready){previous=key;oldW=w;oldH=h;ready=true;return;}
        if(key==previous)return;
        bool windowChanged=key.width!=previous.width||key.height!=previous.height||key.density!=previous.density;
        remember();auto found=find_if(saved.begin(),saved.end(),[&](const Saved& value){return value.key==key;});
        if(found!=saved.end()){
            for(int i=0;i<5;i++){panels[i].x=found->columns[i].x;panels[i].y=found->columns[i].y;}
            for(int i=0;i<6;i++){widgets[i].x=found->hud[i].x;widgets[i].y=found->hud[i].y;}
            for(int i=0;i<3;i++){offsetX[i]=found->offsets[i].x;offsetY[i]=found->offsets[i].y;}
            for(auto& item:found->shortcuts){item.first->quickX=item.second.x;item.first->quickY=item.second.y;}
            for(auto& window:windows){auto popup=find_if(found->popups.begin(),found->popups.end(),[&](const Popup& value){return value.row==window.r;});if(popup!=found->popups.end()){window.x=popup->x;window.y=popup->y;}}
        }else{
            for(auto& panel:panels){panel.x=project(panel.x,max(1.f,oldW-152),max(1.f,w-152));panel.y=project(panel.y,max(1.f,oldH-50),max(1.f,h-50));}
            for(auto& box:widgets){box.x=project(box.x,max(1.f,oldW-box.w),max(1.f,w-box.w));box.y=project(box.y,max(1.f,oldH-box.h),max(1.f,h-box.h));}
            for(int i=0;i<3;i++){offsetX[i]=project(offsetX[i],oldW,w);offsetY[i]=project(offsetY[i],oldH,h);}
            for(auto& panel:panels)for(auto& row:panel.rows){
                if(row.quickX>=0)row.quickX=project(row.quickX,previous.width/previous.density,key.width/key.density);
                if(row.quickY>=0)row.quickY=project(row.quickY,previous.height/previous.density,key.height/key.density);
            }
            for(auto& window:windows){window.x=project(window.x,max(1.f,oldW-152),max(1.f,w-152));window.y=project(window.y,max(1.f,oldH-window.h),max(1.f,h-window.h));}
        }
        previous=key;oldW=w;oldH=h;
        if(windowChanged)cancelPointerState();
    }
} layoutMemory;
