#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
namespace OculusPickupRequest {
struct Params{unsigned config=0,op=0,resin=0,extra=0,aux=0;bool flags[5]{};};
// The eleven entries in the project's oculus category. Never apply the
// interaction template to arbitrary gadgets or guess an entity runtime ID.
inline constexpr unsigned configs[]={70590086,70590081,70590004,70590063,70590031,70590021,70590041,70590057,70590074,70590088,73094157};
inline bool knownConfig(unsigned config){for(auto id:configs)if(id==config)return true;return false;}
inline bool verifiedTemplate(unsigned config,Params& out){
 if(!knownConfig(config))return false;
 // Captured complete request, followed by device-confirmed paired pickup:
 // config 70590004, op 0, resin 1, all extra fields and flags zero.
 // Sharing this template with the other categories still needs device testing.
 out=Params{};out.config=config;out.resin=1;return true;
}
inline unsigned word(const unsigned char* data,unsigned offset){unsigned v=0;std::memcpy(&v,data+offset,4);return v;}
inline bool decode(const unsigned char* data,std::size_t size,unsigned runtime,Params& out){
 if(!data||size<0x3c||word(data,0x30)!=runtime||!runtime)return false;
 Params p;p.config=word(data,0x38);p.op=word(data,0x34);p.resin=word(data,0x20);p.extra=word(data,0x18);p.aux=word(data,0x1c);
 if(!p.config||p.op!=0||p.resin>8||p.extra||p.aux||word(data,0x28)||data[0x24])return false;
 const unsigned offsets[]={0x2f,0x25,0x2c,0x2e,0x2d};
 for(unsigned i=0;i<5;++i){if(data[offsets[i]]>1)return false;p.flags[i]=data[offsets[i]]!=0;}
 out=p;return true;
}
template<class Submit>inline void invoke(Submit submit,void* manager,unsigned runtime,const Params&p){
 submit(manager,runtime,p.config,int(p.op),int(p.resin),p.extra,p.flags[0],p.flags[1],p.flags[2],p.aux,p.flags[3],p.flags[4],nullptr);
}
}
