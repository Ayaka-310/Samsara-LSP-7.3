#pragma once
#include "SpawnLayout.hpp"
#include <array>
#include <mutex>
#include <chrono>
namespace PositionEditor {
using Point=SpawnLayout::Point;
struct Transform {Point offset{0,0,3};float yaw=0,scale=1;};
struct Placement {bool enabled=false,anchored=false;uint64_t world=0;uint32_t scene=0;Point origin;Transform transform;};
struct Frame {
 bool enabled=false,ready=false;double time=0;
 Point center;std::array<Point,3> axes{};
 std::array<bool,3> axisVisible{};
 std::vector<Point> points;Placement placement;
};
inline std::mutex mutex;
inline Placement state;
inline SpawnLayout::Layout layout,builtin;
inline std::string sourcePath,builtinPath;
inline Frame output;
inline uint64_t revision=0;
inline double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
inline Point place(Point p,const Placement& at){
 float angle=at.transform.yaw*0.017453292519943295f,c=std::cos(angle),s=std::sin(angle),scale=at.transform.scale;
 return {at.origin.x+at.transform.offset.x+scale*(p.x*c+p.z*s),
         at.origin.y+at.transform.offset.y+scale*p.y,
         at.origin.z+at.transform.offset.z+scale*(-p.x*s+p.z*c)};
}
inline bool matches(const Placement& at,uint64_t world,uint32_t scene){
 return at.anchored&&at.world==world&&at.scene==scene;
}
inline float drag(float dx,float dy,Point center,Point axis,float width,float height){
 float x=(axis.x-center.x)*width,y=(axis.y-center.y)*height,length=x*x+y*y;
 return length>16?(dx*x+dy*y)/length:0;
}
inline void configure(bool enabled,Transform transform){
 if(!std::isfinite(transform.offset.x)||!std::isfinite(transform.offset.y)||!std::isfinite(transform.offset.z)||
    !std::isfinite(transform.yaw)||!std::isfinite(transform.scale)||transform.scale<=0)return;
 std::lock_guard<std::mutex> lock(mutex);
 if(enabled!=state.enabled){state.anchored=false;output={};}
 if(state.enabled!=enabled||state.transform.offset.x!=transform.offset.x||state.transform.offset.y!=transform.offset.y||
    state.transform.offset.z!=transform.offset.z||state.transform.yaw!=transform.yaw||state.transform.scale!=transform.scale)++revision;
 state.enabled=enabled;state.transform=transform;
}
inline bool enabled(){std::lock_guard<std::mutex> lock(mutex);return state.enabled;}
inline void reset(){std::lock_guard<std::mutex> lock(mutex);state.anchored=false;output={};++revision;}
inline void select(const SpawnLayout::Layout& value,const std::string& path,bool isBuiltin=false){
 std::lock_guard<std::mutex> lock(mutex);
 if(isBuiltin){builtin=value;builtinPath=path;if(!layout.points.empty())return;}
 layout=value;sourcePath=path;output={};++revision;
}
inline void selectBuiltin(){std::lock_guard<std::mutex> lock(mutex);layout=builtin;sourcePath=builtinPath;output={};++revision;}
inline std::string path(){std::lock_guard<std::mutex> lock(mutex);return sourcePath;}
inline Frame snapshot(){std::lock_guard<std::mutex> lock(mutex);return output;}
inline Placement placement(){std::lock_guard<std::mutex> lock(mutex);return state;}
template<class Project>void sample(uint64_t world,uint32_t scene,Point player,Project project){
 Placement at;std::vector<Point> source;uint64_t serial;
 {
  std::lock_guard<std::mutex> lock(mutex);if(!state.enabled)return;
  if(!state.anchored||state.world!=world||state.scene!=scene){state.origin=player;state.world=world;state.scene=scene;state.anchored=true;++revision;}
  at=state;source=layout.points;serial=revision;
 }
 Frame next;next.enabled=true;next.time=now();next.placement=at;
 Point center=place({},at);next.ready=project(center,next.center);
 for(int i=0;i<3;++i){
  Point p=center;if(i==0)p.x+=1;if(i==1)p.y+=1;if(i==2)p.z+=1;
  next.axisVisible[i]=project(p,next.axes[i]);
 }
 for(auto p:source){Point screen;if(project(place(p,at),screen))next.points.push_back(screen);}
 std::lock_guard<std::mutex> lock(mutex);if(serial==revision&&state.enabled)output=std::move(next);
}
}
