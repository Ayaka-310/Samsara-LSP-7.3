#pragma once
#include <cstdint>
#include <cstddef>
namespace CurrentComponents {
inline bool same(uintptr_t a,uintptr_t b){return (a&0x00ffffffffffffffULL)==(b&0x00ffffffffffffffULL);}
template<class Memory> bool classIs(Memory&m,uintptr_t object,const char*expected){
 if(!object)return false;auto klass=m.template value<uintptr_t>(object);auto name=m.template value<uintptr_t>(klass+0x50);char text[64]{};
 if(!m.read(name,text,sizeof text))return false;
 for(size_t i=0;i<sizeof text;i++){if(text[i]!=expected[i])return false;if(!expected[i])return true;}return false;
}
template<class Memory> uintptr_t movement(Memory&m,uintptr_t actor){
 if(!actor)return 0;
 // View and logic component managers are separate instances of NPGGJPICNPG.
 const uintptr_t offsets[]={0x1e8,0x1c0};
 for(uintptr_t offset:offsets){
  auto manager=m.template value<uintptr_t>(actor+offset);
  if(!classIs(m,manager,"NPGGJPICNPG")||!same(m.template value<uintptr_t>(manager+0x38),actor))continue;
  auto array=m.template value<uintptr_t>(manager+0x78);auto count=m.template value<uint64_t>(array+0x18);if(!array||count>256)continue;
  for(uint64_t i=0;i<count;i++){
   auto component=m.template value<uintptr_t>(array+0x20+i*8);
   if(classIs(m,component,"VCHumanoidMove")&&same(m.template value<uintptr_t>(component+0x28),actor))return component;
  }
 }
 return 0;
}
}
