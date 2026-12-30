#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <chrono>
#include <string>
#include <vector>

namespace EntityDrawing {
struct Point { float x=0, y=0, z=0; };
struct Viewport { float x=0, y=0, w=1, h=1; };
struct Entity {
    uint64_t address=0;
    uint32_t config=0, runtime=0;
    int type=0;
    bool character=false;
    std::string name,icon;
    Point screen;
    float distance=0;
};
struct TeamMember {uint32_t config=0,runtime=0;std::string icon;bool active=false;uint64_t guid=0;};
struct Target {Entity entity;float hp=0,maxHp=0;bool valid=false,healthKnown=false;};
struct Ray {Point origin,direction;};
struct Bounds {Point center,extents;};
struct Snapshot {
    uint64_t world=0;
    std::array<TeamMember,4> team{};
    bool teamReady=false;
    Target target;
    std::vector<Entity> entities;
    unsigned characters=0, others=0;
    std::string status="Waiting for game";
    double sampledAt=0;
    bool ready=false;
};
inline bool finite(Point p) {
    return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);
}
// Unity viewport coordinates have a bottom-left origin; ImGui uses top-left.
inline bool rayBounds(const Ray& ray,const Bounds& bounds,float& distance){
    if(!finite(ray.origin)||!finite(ray.direction)||!finite(bounds.center)||!finite(bounds.extents)||
       bounds.extents.x<0||bounds.extents.y<0||bounds.extents.z<0)return false;
    float first=0,last=500;
    const float origin[]={ray.origin.x,ray.origin.y,ray.origin.z},direction[]={ray.direction.x,ray.direction.y,ray.direction.z};
    const float center[]={bounds.center.x,bounds.center.y,bounds.center.z},extent[]={bounds.extents.x,bounds.extents.y,bounds.extents.z};
    for(int axis=0;axis<3;axis++){
        if(std::abs(direction[axis])<1e-6f){if(origin[axis]<center[axis]-extent[axis]||origin[axis]>center[axis]+extent[axis])return false;continue;}
        float a=(center[axis]-extent[axis]-origin[axis])/direction[axis],b=(center[axis]+extent[axis]-origin[axis])/direction[axis];
        if(a>b)std::swap(a,b);first=std::max(first,a);last=std::min(last,b);
        if(first>last)return false;
    }
    distance=first;return last>=0;
}
inline bool toScreen(Point p, Viewport r, Point& result) {
    if (!finite(p)||p.z<=.01f||!std::isfinite(r.x)||!std::isfinite(r.y)||
        !std::isfinite(r.w)||!std::isfinite(r.h)||r.w<=0||r.h<=0||r.w>1.01f||r.h>1.01f)
        return false;
    result={r.x+p.x*r.w, 1-(r.y+p.y*r.h), p.z};
    return finite(result)&&result.x>=0&&result.x<=1&&result.y>=0&&result.y<=1;
}
inline std::string label(const Entity& e) {
    char details[96];
    snprintf(details,sizeof(details)," [%u et=%d] [%.1fm]",e.config,e.type,e.distance);
    return e.name+details;
}
inline bool fresh(const Snapshot& s,double now) {
    return s.ready&&std::isfinite(now)&&now>=s.sampledAt&&now-s.sampledAt<=.5;
}
inline bool canRequestSwitch(const Snapshot& current,int slot,uint64_t guid,uint32_t config,double now){
    return slot>=0&&slot<4&&guid&&config&&fresh(current,now)&&current.world&&current.teamReady&&
        current.team[slot].guid==guid&&current.team[slot].config==config&&!current.team[slot].active;
}
struct GlowOptions {
    bool enabled=false,characters=true,monsters=true,self=true;
    int color=0,limit=6;
    float width=1.2f,radius=7,strength=1,range=45,height=1080,density=1;
};
inline GlowOptions sanitizeGlow(GlowOptions o){
    auto safe=[](float v,float fallback,float low,float high){return std::isfinite(v)?std::clamp(v,low,high):fallback;};
    o.color=std::clamp(o.color,0,4);o.limit=std::clamp(o.limit,1,12);
    o.width=safe(o.width,1.2f,.4f,3.5f);o.radius=safe(o.radius,7,2,14);
    o.strength=safe(o.strength,1,.2f,2);o.range=safe(o.range,45,5,150);
    o.height=safe(o.height,1080,128,8192);o.density=safe(o.density,1,.5f,6);
    return o;
}
inline Point glowTint(int color){
    switch(color){case 1:return {.61f,.28f,1};case 2:return {.12f,.85f,1};case 3:return {1,.7f,.2f};case 4:return {1,1,1};default:return {1,.16f,.52f};}
}
struct GlowBand {float width,alpha;};
inline GlowBand glowBand(GlowOptions o,float pixelWorld,float height,int layer){
    o=sanitizeGlow(o);
    if(!std::isfinite(pixelWorld)||pixelWorld<=0||!std::isfinite(height)||height<=0)return {0,0};
    float core=std::min(pixelWorld*o.density*o.width,std::clamp(height*.035f,.015f,.15f));
    float halo=std::max(core+.002f,std::min(pixelWorld*o.density*(o.width+o.radius),std::clamp(height*.18f,.03f,.75f)));
    if(layer==0)return {core,std::min(.95f,.85f*o.strength)};
    if(layer==1)return {(core+halo)*.5f,std::min(.35f,.16f*o.strength)};
    return {halo,std::min(.12f,.045f*o.strength)};
}
inline double now() {return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
#ifdef SAMSARA_HEADLESS
inline Snapshot testSnapshot;
inline bool testDrawingWanted=false;
inline void configure(bool enabled,float) {testDrawingWanted=enabled;}
inline void configureGlow(GlowOptions) {}
inline std::string takeGlowNotice(){return {};}
inline int testSwitchSlot=-1,testSwitchCount=0;
inline uint64_t testSwitchGuid=0;
inline bool requestSwitch(int slot,uint64_t guid,uint32_t config){
    if(!canRequestSwitch(testSnapshot,slot,guid,config,now()))return false;
    testSwitchSlot=slot;testSwitchGuid=guid;testSwitchCount++;return true;
}
inline std::string takeSwitchNotice(){return {};}
inline void configureHud(bool,bool) {}
inline void configureCape(bool,int,float,float,bool) {}
inline void start() {}
inline Snapshot snapshot() {return testSnapshot;}
#else
void configure(bool enabled,float range);
void configureGlow(GlowOptions options);
std::string takeGlowNotice();
bool requestSwitch(int slot,uint64_t guid,uint32_t config);
std::string takeSwitchNotice();
void configureHud(bool team,bool target);
void configureCape(bool enabled,int style,float length,float width,bool motion);
void start();
Snapshot snapshot();
#endif
}
