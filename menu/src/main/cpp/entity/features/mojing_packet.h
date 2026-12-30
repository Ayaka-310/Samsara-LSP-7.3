#pragma once
#include "current_silent_packet.h"
namespace MojingPacket {
inline std::vector<uint8_t*> rotations(SilentPacket::Slice frame,uint32_t actor){
 using namespace SilentPacket;
 if(!frame.data||!actor||frame.size<12||frame.size>65536)return {};
 auto*p=frame.data;
 auto be16=[](const uint8_t*a){return (unsigned(a[0])<<8)|a[1];};
 auto be32=[](const uint8_t*a){return (uint32_t(a[0])<<24)|(uint32_t(a[1])<<16)|(uint32_t(a[2])<<8)|a[3];};
 if(be16(p)!=0x4567||be16(p+2)!=unionCommand||be16(p+frame.size-2)!=0x89ab)return {};
 auto header=be16(p+4),body=be32(p+6);if(uint64_t(header)+body+12!=frame.size)return {};
 std::vector<uint8_t*> out;
 for(auto command:children({p+10+header,body},12)){
  if(!hasValue(command,2,combatCommand))continue;
  for(auto combat:children(command,14))for(auto invocation:children(combat,14)){
   if(!hasValue(invocation,6,7))continue;
   for(auto move:children(invocation,8)){
    if(!hasValue(move,1,actor))continue;
    for(auto motion:children(move,2))for(auto vector:children(motion,2)){
     uint8_t*xyz[3]{};if(coordinates(vector,xyz))out.insert(out.end(),xyz,xyz+3);
     if(out.size()>384)return {};
    }
   }
  }
 }
 return out;
}
inline bool patch(uint8_t*data,size_t length,uint32_t actor,const float*angles){
 if(!angles)return false;for(int i=0;i<3;i++)if(!std::isfinite(angles[i])||std::fabs(angles[i])>100000)return false;
 auto out=rotations({data,length},actor);if(out.empty())return false;
 for(size_t i=0;i<out.size();i++)std::memcpy(out[i],angles+i%3,4);
 return true;
}
}
