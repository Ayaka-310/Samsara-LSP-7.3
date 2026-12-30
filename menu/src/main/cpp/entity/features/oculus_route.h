#pragma once
#include <cstddef>
#include <cmath>
namespace OculusRoute {
inline unsigned heightCount(bool known){return known?1u:4u;}
inline float height(bool known,float actual,unsigned index){
 constexpr float levels[]={0.f,50.f,100.f,150.f};
 return known?actual:levels[index<4?index:3];
}
template<class Targets>std::size_t nearest(const Targets& targets,float x,float z,float radius){
 auto result=targets.size();float best=radius*radius;
 for(std::size_t i=0;i<targets.size();++i){const auto&t=targets[i];
  if(!t.id||!t.entity||!std::isfinite(t.xyz[0])||!std::isfinite(t.xyz[1])||!std::isfinite(t.xyz[2]))continue;
  float dx=t.xyz[0]-x,dz=t.xyz[2]-z,d=dx*dx+dz*dz;
  if(std::isfinite(d)&&d<=best){best=d;result=i;}
 }return result;
}
template<class Targets>std::size_t nearest3d(const Targets& targets,float x,float y,float z,float radius){
 auto result=targets.size();float best=radius*radius;
 for(std::size_t i=0;i<targets.size();++i){const auto&t=targets[i];
  if(!t.id||!t.entity)continue;
  float dx=t.xyz[0]-x,dy=t.xyz[1]-y,dz=t.xyz[2]-z,d=dx*dx+dy*dy+dz*dz;
  if(std::isfinite(d)&&d<=best){best=d;result=i;}
 }return result;
}
}
