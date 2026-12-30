#pragma once
void setMenuVisible(bool);
struct MusicState {
    S title="Music",artist,line="Lyrics",secondary,status="Search in Misc > Music Player";
    bool playing=false,loading=false,logged=false,karaoke=false;
    int position=0,duration=0,coverVersion=-1;
    float highlight=0;
    unsigned texture=0;
    vector<S> tracks;
} musicState;
struct MusicRegion {int action;float x,y,w,h;};
vector<MusicRegion> musicRegions;
vector<pair<int,int>> musicCommands;
S musicRequest;
bool musicPanel=false;
int musicConfigVolume=-1,musicConfigOffset=99999,musicConfigMode=-1;
int musicSelected=-1;
bool musicMoved=false;
float musicPressX=0,musicOriginX=0,musicOriginY=0;
MusicRegion musicPressed{};
void musicCommand(int action,int value=0,S request={}){
    if(musicCommands.size()<24){musicCommands.emplace_back(action,value);if(action==1||action==9)musicRequest=std::move(request);}
}
Row* musicRow(){for(auto& row:panels[4].rows)if(row.id=="Music Player")return &row;return nullptr;}
S musicTime(int ms){char value[32];snprintf(value,sizeof value,"%d:%02d",max(0,ms)/60000,max(0,ms)/1000%60);return value;}
float musicWidth(const S& text,float size){return textFace(text)->CalcTextSizeA(size*z,100000,0,text.c_str()).x/z;}
void musicText(float x,float y,const S& text,float size,C c,float opacity=1,float align=0){
    dl->AddText(textFace(text),size*z,pt(x-align*musicWidth(text,size),y-size*.5f),color(c,opacity),text.c_str());
}
void musicArrow(float x,float y,int direction,C c){
    float a=direction>0?1.f:-1.f;
    dl->AddTriangleFilled(pt(x-3*a,y-4),pt(x-3*a,y+4),pt(x+3*a,y),color(c));
    line(x+4*a,y-4,x+4*a,y+4,c,1.3f);
}
void drawMusicWidget(Box& box,float x,float y,float visibility){
    auto* row=musicRow();if(!row||(!row->on&&!edit))return;
    int theme=int(gui->items[1].v);bool light=theme==1&&gui->items[2].v==0;
    C bg=theme==2?0x101314:light?0xeaf0ff:head,txt=light?0x2a344a:fg;
    C ac=theme==2?0x3a85e2:theme==1?(light?0x648fe8:0x9747ff):accent;
    auto* previous=font;font=theme==2?rock:theme==1?product:google;
    rect(x,y+2,box.w,box.h,0,7,.16f);rect(x,y,box.w,box.h,bg,7,.91f);
    dl->AddRect(pt(x,y),pt(x+box.w,y+box.h),color(ac,.2f),7*z,0,max(1.f,.6f*z));
    rect(x+9,y+9,44,44,light?0xd4ddec:0x282c39,5);
    if(musicState.texture)dl->AddImageRounded((ImTextureID)(uintptr_t)musicState.texture,pt(x+9,y+9),pt(x+53,y+53),V(0,0),V(1,1),color(0xffffff),5*z);
    else {dot(x+31,y+31,12,ac,.22f);dot(x+31,y+31,4,ac,.7f);}
    clip(x+62,y+6,box.w-71,47);
    musicText(x+62,y+17,musicState.title,9.2f,txt);
    musicText(x+62,y+31,musicState.artist,7.6f,txt,.65f);
    musicText(x+62,y+43,musicState.status,6.7f,txt,.5f);pop();
    musicArrow(x+78,y+62,-1,txt);musicArrow(x+158,y+62,1,txt);
    if(musicState.playing){rect(x+115,y+57,2.5f,10,ac,1);rect(x+121,y+57,2.5f,10,ac,1);}
    else dl->AddTriangleFilled(pt(x+115,y+57),pt(x+115,y+67),pt(x+124,y+62),color(ac));
    float progress=musicState.duration>0?clamp(float(musicState.position)/musicState.duration,0.f,1.f):0;
    rect(x+10,y+77,box.w-20,3,txt,1.5f,.12f);rect(x+10,y+77,(box.w-20)*progress,3,ac,1.5f);
    label(x+10,y+87,musicTime(musicState.position),6.5f,txt,.55f);
    label(x+box.w-10,y+87,musicTime(musicState.duration),6.5f,txt,.55f,1);
    clip(x+10,y+94,box.w-20,28);
    float lyricWidth=musicWidth(musicState.line,8.2f),left=x+box.w*.5f-lyricWidth*.5f;
    if(lyricWidth>box.w-20)left=x+10;
    musicText(left,y+102,musicState.line,8.2f,musicState.karaoke?txt:ac,musicState.karaoke?.7f:.95f);
    if(musicState.highlight>0){
        vector<size_t> ends{0};for(size_t i=0;i<musicState.line.size();){unsigned char c=musicState.line[i];i+=c<0x80?1:c<0xe0?2:c<0xf0?3:4;ends.push_back(min(i,musicState.line.size()));}
        float count=musicState.highlight*(ends.size()-1);size_t full=min(size_t(count),ends.size()-1);
        float filled=musicWidth(musicState.line.substr(0,ends[full]),8.2f);
        if(full+1<ends.size())filled+=(musicWidth(musicState.line.substr(0,ends[full+1]),8.2f)-filled)*(count-full);
        clip(left,y+94,filled,16);musicText(left,y+102,musicState.line,8.2f,ac);pop();
    }
    musicText(x+box.w*.5f,y+116,musicState.secondary,6.8f,txt,.5f,.5f);pop();
    if(!menu&&!edit&&opacity<.01f){
        auto region=[&](int action,float X,float Y,float w,float h){musicRegions.push_back({action,X*scale,Y*scale,w*scale,h*scale});};
        region(20,x+6,y+6,box.w-12,44);
        region(3,x+63,y+50,30,23);region(4,x+103,y+50,30,23);region(5,x+143,y+50,30,23);
        region(6,x+8,y+73,box.w-16,19);region(100,x,y,box.w,box.h);
    }
    font=previous;alpha=visibility;
}
bool musicTouch(int action,float x,float y,float dx,float dy){
    if(action==0){
        musicSelected=-1;musicMoved=false;
        for(const auto& region:musicRegions)if(x>=region.x&&x<region.x+region.w&&y>=region.y&&y<region.y+region.h){musicPressed=region;musicSelected=region.action;musicPressX=x;musicOriginX=widgets[5].x;musicOriginY=widgets[5].y;return true;}
        return false;
    }
    if(musicSelected<0)return false;
    if(action==1){musicMoved=true;if(musicSelected!=6){widgets[5].x=clamp(musicOriginX+dx/scale,0.f,max(0.f,W-widgets[5].w));widgets[5].y=clamp(musicOriginY+dy/scale,0.f,max(0.f,H-widgets[5].h));}}
    if(action==2||action==3){
        if(action==2){
            if(musicSelected==6&&musicState.duration>0)musicCommand(6,int(clamp((musicPressX+dx-musicPressed.x)/musicPressed.w,0.f,1.f)*1000000));
            else if(!musicMoved&&musicSelected==20){musicPanel=true;setMenuVisible(true);}
            else if(!musicMoved&&musicSelected<20)musicCommand(musicSelected);
        }
        musicSelected=-1;saveConfiguration();
    }
    return true;
}
void syncMusicControls(){
    auto* row=musicRow();if(!row)return;
    static bool previous=true;
    if(previous&&!row->on)musicCommand(10);previous=row->on;
    for(auto& setting:row->items){
        if(setting.name=="Music Volume"){int value=int(setting.v*1000);if(value!=musicConfigVolume){musicCommand(11,value);musicConfigVolume=value;}}
        if(setting.name=="Lyric Offset"){int value=int(setting.v);if(value!=musicConfigOffset){musicCommand(12,value);musicConfigOffset=value;}}
        if(setting.name=="Playback Mode"){int value=int(setting.v);if(value!=musicConfigMode){musicCommand(13,value);musicConfigMode=value;}}
        if(setting.type==3&&setting.v){
            setting.v=0;
            if(setting.name=="Open Music")musicPanel=true;
            else if(setting.name=="NetEase Login")musicCommand(2);
            else if(setting.name=="Music Logout")musicCommand(8);
            else if(setting.name=="Search Songs")musicCommand(1,0,row->items[0].text);
            else if(setting.name=="Load Playlist")musicCommand(9,0,row->items[2].text);
        }
    }
}
void drawMusicPanel(){
    if(!menu||!musicPanel)return;
    auto* row=musicRow();if(!row)return;
    auto* old=dl;auto* previousFont=font;dl=ImGui::GetForegroundDrawList();transform(1);alpha=1;taken=false;
    int theme=int(gui->items[1].v);bool light=theme==1&&gui->items[2].v==0;
    font=theme==2?rock:theme==1?product:google;
    C background=theme==2?0x101314:light?0xeaf0ff:head;
    C text=light?0x2a344a:fg,active=theme==2?0x3a85e2:theme==1?(light?0x648fe8:0x9747ff):accent;
    float w=min(320.f,W-16),h=min(290.f,H-16),x=(W-w)*.5f,y=(H-h)*.5f;
    rect(x,y,w,h,background,8,.98f);label(x+12,y+14,"NetEase Music",10,text);
    label(x+w-15,y+14,"x",12,text);if(hit(x+w-30,y,30,27)&&click())musicPanel=false;
    rect(x+10,y+31,w-83,24,light?0xffffff:field,4);clip(x+15,y+31,w-93,24);musicText(x+16,y+43,row->items[0].text.empty()?translated("Song or artist…"):row->items[0].text,8,text);pop();
    if(hit(x+10,y+31,w-83,24)&&click()){textEditing=&row->items[0];focusSearch=true;}
    rect(x+w-65,y+31,55,24,active,4,.25f);label(x+w-37.5f,y+43,"Search",8,text,1,.5f);
    if(hit(x+w-65,y+31,55,24)&&click())musicCommand(1,0,row->items[0].text);
    label(x+12,y+69,musicState.logged?"Signed in":"Sign in",8,active);
    if(hit(x+10,y+57,75,22)&&click())musicCommand(2);
    clip(x+91,y+57,w-102,22);musicText(x+94,y+69,musicState.status,7,text,.65f);pop();
    static float scroll=0;
    float area=h-135;
    if(hit(x+10,y+82,w-20,area))scroll-=ImGui::GetIO().MouseWheel*25;
    scroll=clamp(scroll,0.f,max(0.f,float(musicState.tracks.size())*23-area));
    clip(x+10,y+82,w-20,area);
    for(int i=0;i<int(musicState.tracks.size());i++){
        float Y=y+82+i*23-scroll;
        bool hover=hit(x+10,Y,w-20,22);if(hover)rect(x+10,Y,w-20,22,active,3,.18f);
        musicText(x+16,Y+11,musicState.tracks[i],8,text);if(hover&&click()){row->on=true;musicCommand(7,i);}
    }
    if(musicState.tracks.empty())label(x+16,y+99,"Search songs or load a playlist ID in settings",7.5f,text,.55f);
    pop();
    clip(x+12,y+h-44,w-122,22);musicText(x+12,y+h-32,musicState.title,8,text);pop();
    musicArrow(x+w-92,y+h-32,-1,text);musicArrow(x+w-25,y+h-32,1,text);
    label(x+w-59,y+h-32,musicState.playing?"||":">",11,active,1,.5f);
    if(hit(x+w-108,y+h-44,30,24)&&click())musicCommand(3);
    if(hit(x+w-74,y+h-44,30,24)&&click())musicCommand(4);
    if(hit(x+w-40,y+h-44,30,24)&&click())musicCommand(5);
    float progress=musicState.duration>0?clamp(float(musicState.position)/musicState.duration,0.f,1.f):0;
    rect(x+12,y+h-15,w-24,3,text,2,.15f);rect(x+12,y+h-15,(w-24)*progress,3,active,2);
    if(musicState.duration>0&&hit(x+12,y+h-21,w-24,15)&&click())musicCommand(6,int(clamp((mx-x-12)/(w-24),0.f,1.f)*1000000));
    font=previousFont;dl=old;taken=false;
}
