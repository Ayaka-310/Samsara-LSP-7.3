#pragma once
#include <cstdint>
namespace ChestOpenRequest {
inline constexpr uint64_t finishDelayMs=65;
// Replayed successfully against nearby chest config 70211002 on 2026-10-21.
// Entity type 26 must be checked separately against the current world snapshot.
template<class Submit> inline void invoke(Submit submit,void* manager,unsigned runtime,unsigned config,bool start){
 submit(manager,runtime,config,start?1:0,1,0,false,false,false,0,false,false,nullptr);
}
inline bool canStart(uint64_t time,uint64_t until){return time<until&&until-time>finishDelayMs;}
}
