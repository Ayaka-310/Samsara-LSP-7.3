#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include "current_components.h"

// CN 7.2, build 6d85e314. Detector coordinates describe a hint area, not
// necessarily the collectible itself. They may rank work, never remove it.
namespace OculusServer {
struct Hint {
 uint32_t material=0,scene=0,group=0,config=0,layer=0,radius=0;
 float xyz[3]{};
};
inline bool valid(const Hint& h){
 if(!h.material||!h.scene||!h.group||!h.config||!h.radius||h.radius>10000)return false;
 for(float v:h.xyz)if(!std::isfinite(v)||std::fabs(v)>100000)return false;
 return true;
}
inline bool covers(const Hint& h,uint32_t scene,const float* xyz){
 if(!valid(h)||h.scene!=scene||!xyz)return false;
 const double dx=double(xyz[0])-h.xyz[0],dz=double(xyz[2])-h.xyz[2];
 return std::isfinite(dx)&&std::isfinite(dz)&&dx*dx+dz*dz<=double(h.radius)*h.radius;
}
inline bool preferred(const std::vector<Hint>& hints,uint32_t scene,const float* xyz){
 return std::any_of(hints.begin(),hints.end(),[&](const auto& h){return covers(h,scene,xyz);});
}
template<class Memory> std::vector<Hint> snapshot(Memory& m,uintptr_t globals){
 auto pointer=[&](uintptr_t p){return m.template value<uintptr_t>(p);};
 auto is=[&](uintptr_t p,const char* name){return CurrentComponents::classIs(m,p,name);};
 std::vector<Hint> out;
 const auto manager=pointer(globals+0xb960);
 if(!is(manager,"KHMLBFDPOGL"))return out;
 const auto modules=pointer(manager+0x28);
 const auto count=m.template value<uint64_t>(modules+0x18);
 if(!modules||count>32)return out;
 for(uint64_t i=0;i<count;i++){
  const auto module=pointer(modules+0x20+i*8);
  if(!is(module,"BLDKIDPIANJ"))continue;
  const auto dict=pointer(module+0x20);
  if(!is(dict,"Dictionary`2"))continue;
  // FindEntry's native implementation at 0x43b945c reads entries at +0x28.
  const auto entries=pointer(dict+0x28);
  const auto capacity=m.template value<uint64_t>(entries+0x18);
  if(!entries||capacity>256)continue;
  for(uint64_t j=0;j<capacity;j++){
   const auto entry=entries+0x20+j*24;
   if(m.template value<int32_t>(entry)<0)continue;
   const auto key=m.template value<uint32_t>(entry+8);
   const auto value=pointer(entry+16);
   if(!key||!is(value,"SeverDetectorData"))continue;
   Hint h;h.material=m.template value<uint32_t>(value+0x10);
   h.scene=m.template value<uint32_t>(value+0x14);
   if(!m.read(value+0x18,h.xyz,sizeof h.xyz))continue;
   h.radius=m.template value<uint32_t>(value+0x24);
   h.group=m.template value<uint32_t>(value+0x28);
   h.config=m.template value<uint32_t>(value+0x2c);
   h.layer=m.template value<uint32_t>(value+0x30);
   if(key==h.material&&valid(h))out.push_back(h);
  }
  if(pointer(dict+0x28)!=entries||pointer(module+0x20)!=dict)return {};
 }
 if(pointer(globals+0xb960)!=manager||pointer(manager+0x28)!=modules)return {};
 return out;
}

// Both independent server messages must match our outstanding interaction.
// Absence, generic despawn, a successful request alone, and detector completion
// are deliberately insufficient to confirm an individual collection.
struct Receipt {
 uint32_t runtime=0,config=0;uint64_t until=0;bool accepted=false,picked=false;
 void clear(){*this={};}
 void begin(uint32_t id,uint32_t cfg,uint64_t deadline){*this={id,cfg,deadline,false,false};}
 bool active(uint64_t now)const{return runtime&&now<=until;}
 void reply(uint32_t id,uint32_t cfg,int ret,uint32_t kind,uint32_t op,uint64_t now){
  if(active(now)&&id==runtime&&cfg==config&&ret==0&&kind==2&&op==0)accepted=true;
 }
 void disappear(uint32_t id,uint32_t reason,uint64_t now){
  if(active(now)&&id==runtime&&reason==13)picked=true;
 }
 bool confirmed(uint32_t id,uint32_t cfg,uint64_t now)const{
  return active(now)&&id==runtime&&cfg==config&&accepted&&picked;
 }
};
template<class Memory> void readReply(Memory& m,uintptr_t message,Receipt& receipt,uint64_t now){
 if(!CurrentComponents::classIs(m,message,"JEPPJNGMPPE"))return;
 uint32_t fields[6]{};if(!m.read(message+0x18,fields,sizeof fields))return;
 receipt.reply(fields[4],fields[3],int32_t(fields[5]),fields[1],fields[0],now);
}
template<class Memory> void readDisappear(Memory& m,uintptr_t message,Receipt& receipt,uint64_t now){
 if(!CurrentComponents::classIs(m,message,"FJPBHHOEADM"))return;
 uint32_t reason=0;if(!m.read(message+0x24,&reason,sizeof reason)||reason!=13)return;
 const auto wrapper=m.template value<uintptr_t>(message+0x18);
 // DKHEEHDOEIK<uint> owns a uint[] directly, unlike GIGOPPIAOKB<T>'s List<T>.
 // The native reader at 0x91e5968 loads array +0x10 and count +0x18.
 const auto array=m.template value<uintptr_t>(wrapper+0x10);
 int32_t count=0;if(!wrapper||!array||!m.read(wrapper+0x18,&count,sizeof count)||count<0||count>4096||uint64_t(count)>m.template value<uint64_t>(array+0x18))return;
 for(int32_t i=0;i<count;i++){
  uint32_t id=0;if(!m.read(array+0x20+i*4,&id,sizeof id))return;
  receipt.disappear(id,reason,now);
 }
}
template<class Coordinates,class IsChest> bool uniqueCoordinate(const Coordinates& coordinates,unsigned index,const float* xyz,IsChest chest){
 if(index>=coordinates.size()||!xyz)return false;
 for(unsigned i=0;i<3;i++)if(!std::isfinite(xyz[i]))return false;
 const auto& own=coordinates[index];if(!own.hasHeight||chest(own.mapType))return false;
 const double dx=double(own.x)-xyz[0],dy=double(own.y)-xyz[1],dz=double(own.z)-xyz[2];
 if(dx*dx+dy*dy+dz*dz>1.)return false;
 for(unsigned i=0;i<coordinates.size();i++){
  const auto& c=coordinates[i];if(i==index||chest(c.mapType))continue;
  const double x=double(c.x)-xyz[0],z=double(c.z)-xyz[2],y=c.hasHeight?double(c.y)-xyz[1]:0.;
  if(x*x+y*y+z*z<=64.)return false;
 }
 return true;
}
}
