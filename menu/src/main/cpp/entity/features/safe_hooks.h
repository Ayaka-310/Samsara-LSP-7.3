#pragma once
// ARM64 entry detachment. Trampolines and original function pointers live for
// the process lifetime: an in-flight/stale-I-cache caller can always finish.
// This deliberately does NOT use DobbyDestroy on live hooks.
#include <atomic>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <vector>
#ifndef MODGLASS_SAFE_HOOK_TEST
#include "dobby.h"
#include <sys/mman.h>
#include <unistd.h>
#endif
namespace SafeHooks {
enum Group {Energy,Skill,Property,Story,Camera,Cinematic,Uid,Boundary,Pickup,
            Scene,Glider,AutoMove,Quest,Paimon,Motion,AntiDither,Unity2,Aura,BattlePickup,Floor,OculusReply,AchievementReply,StoryCamera,DisplayFov,PartySwitch,EffectsFog,EffectsParticles,EffectsClouds,Flight73,Fog73,Combat73,GroupCount};
struct Entry {
 Group group;uintptr_t address;void* replacement;void* original;
 uint32_t before[8]{},after[8]{};
 bool detachable=false,attached=true,foreign=false;
};
struct State {std::mutex mutex;std::vector<Entry> entries;std::atomic<bool> wanted[GroupCount]{};std::atomic<bool> dirty{false};bool nearEnabled=false;};
inline State& state(){static State s;return s;}
inline bool branch(uint32_t word){return (word&0xfc000000u)==0x14000000u;}
inline bool exchangeInstruction(uintptr_t address,uint32_t expected,uint32_t desired){
#ifdef MODGLASS_SAFE_HOOK_TEST
 return SafeHookTest::exchange(address,expected,desired);
#else
#if defined(__aarch64__)
 if(address&3)return false;
 const long pageSize=sysconf(_SC_PAGESIZE);if(pageSize<=0)return false;
 const uintptr_t page=address&~(uintptr_t(pageSize)-1);
 if(mprotect((void*)page,size_t(pageSize),PROT_READ|PROT_WRITE|PROT_EXEC))return false;
 bool ok=__atomic_compare_exchange_n((uint32_t*)address,&expected,desired,false,__ATOMIC_SEQ_CST,__ATOMIC_SEQ_CST);
 __builtin___clear_cache((char*)address,(char*)address+4);
 // Never remove execute permission while other threads can execute this page.
 mprotect((void*)page,size_t(pageSize),PROT_READ|PROT_EXEC);
 return ok;
#else
 return false;
#endif
#endif
}
inline bool tailMatches(const Entry&e){return std::memcmp((void*)(e.address+4),e.before+1,sizeof(e.before)-4)==0;}
inline bool change(Entry&e,bool attach){
 if(e.foreign||e.attached==attach)return !e.foreign;
 if(!e.detachable)return true; // Long branches remain installed, pass-through when off.
 const uint32_t expected=attach?e.before[0]:e.after[0],desired=attach?e.after[0]:e.before[0];
 if(!tailMatches(e)||__atomic_load_n((uint32_t*)e.address,__ATOMIC_ACQUIRE)!=expected){e.foreign=true;return false;}
 if(!exchangeInstruction(e.address,expected,desired))return false; // Retry permission failures next Tick.
 e.attached=attach;return true;
}
inline void want(Group group,bool on){auto&s=state();if(s.wanted[group].exchange(on)!=on)s.dirty=true;}
inline void reconcile(){auto&s=state();if(!s.dirty.exchange(false))return;std::lock_guard<std::mutex>l(s.mutex);for(auto&e:s.entries)if(!change(e,s.wanted[e.group])&&!e.foreign)s.dirty=true;}
struct Frame {~Frame(){reconcile();}};
inline int install(Group group,void* address,void* replacement,void** original,
                   dobby_instrument_callback_t instrument=nullptr){
 auto&s=state();std::lock_guard<std::mutex>l(s.mutex);s.wanted[group]=true;s.dirty=true;
 for(auto&e:s.entries)if(e.address==(uintptr_t)address){
  if(e.group!=group||e.replacement!=replacement||e.foreign)return -1;
  if(!change(e,true))return -1;if(original)*original=e.original;return 0;
 }
 Entry e{};e.group=group;e.address=(uintptr_t)address;e.replacement=replacement;
 if(!address||((uintptr_t)address&3))return -1;
 std::memcpy(e.before,address,sizeof e.before);
 if(!s.nearEnabled){dobby_enable_near_branch_trampoline();s.nearEnabled=true;}
 int result=instrument?DobbyInstrument(address,instrument):DobbyHook(address,replacement,original);
 if(result)return result;
 e.original=original?*original:nullptr;
 std::memcpy(e.after,address,sizeof e.after);
 e.detachable=branch(e.after[0])&&tailMatches(e);
 s.entries.push_back(e);return 0;
}
inline int instrument(Group group,void*address,dobby_instrument_callback_t callback){
 return install(group,address,(void*)callback,nullptr,callback);
}
inline void rollback(void*address){auto&s=state();std::lock_guard<std::mutex>l(s.mutex);
 for(auto&e:s.entries)if(e.address==(uintptr_t)address){change(e,false);return;}}
}
