#pragma once
#include <cstdint>
namespace ChestState {
// HNEKCGKILNO parser 0x13BC78C4: FNV1a ChestLocked -> 101,
// ChestOpened -> 102. Live state is OECHIOBHMHD + 0x13C.
inline constexpr unsigned unknown=0xffffffffu,locked=101,opened=102;
inline bool isLocked(unsigned state){return state==locked;}
inline bool isOpened(unsigned state){return state==opened;}
struct GuardWindow {
 bool used=false,active=false;uint64_t until=0;
 bool start(unsigned state,uint64_t now,uint64_t duration){if(used||!isLocked(state))return false;used=active=true;until=now+duration;return true;}
 bool waiting(uint64_t now)const{return active&&now<until;}
 void release(){active=false;}
 void reset(){*this={};}
};
}
