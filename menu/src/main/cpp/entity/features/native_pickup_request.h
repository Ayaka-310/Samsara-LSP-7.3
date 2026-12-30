#pragma once
#include <cmath>
#include <cstdint>
namespace NativePickupRequest {
// Two ELF-observed manual Sunsettia pickups: type 22, op 0, resin 1,
// all remaining fields zero. Always use IDs from the current live entity.
inline bool candidate(unsigned type,unsigned runtime,unsigned config){return type==22&&runtime&&config;}
inline bool matches(unsigned runtime,unsigned config,uintptr_t entity,unsigned expectedRuntime,unsigned expectedConfig,uintptr_t expectedEntity){
 return runtime&&config&&entity&&expectedEntity&&runtime==expectedRuntime&&config==expectedConfig&&
  (entity&0x00ffffffffffffffULL)==(expectedEntity&0x00ffffffffffffffULL);
}
inline bool within(float x,float y,float z,float tx,float ty,float tz,float radius){
 const double dx=double(x)-tx,dy=double(y)-ty,dz=double(z)-tz;
 return std::isfinite(dx)&&std::isfinite(dy)&&std::isfinite(dz)&&std::isfinite(radius)&&radius>0&&dx*dx+dy*dy+dz*dz<=double(radius)*radius;
}
template<class Submit> inline void invoke(Submit submit,void* manager,unsigned runtime,unsigned config){
 submit(manager,runtime,config,0,1,0,false,false,false,0,false,false,nullptr);
}
}
