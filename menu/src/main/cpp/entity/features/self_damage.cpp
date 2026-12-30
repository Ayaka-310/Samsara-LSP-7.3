#include "game_storage_paths.h"
#include <cstdint>
#include <cstring>
#include <cmath>
#include <cstdio>
#include <mutex>
#include <unordered_map>
#include <chrono>
#include <atomic>
#include <elf.h>
#include "config_search.h"
#include "FeatureSession.hpp"
#include "dobby.h"
#include "safe_hooks.h"
#define ATTACK_API extern "C" __attribute__((visibility("default")))
namespace SelfDamage {
static uintptr_t findDamageConfig(ConfigSearch::Memory&memory,uintptr_t root){
 return ConfigSearch::find(memory,root);
}
struct Vec3{float x,y,z;}; struct N32{uint32_t value,has;};struct N64{uint64_t words[8];};struct N80{uint64_t words[10];};
template<class T>T get(void*p,size_t o){T v;memcpy(&v,(char*)p+o,sizeof v);return v;}
template<class T>void put(void*p,size_t o,T v){memcpy((char*)p+o,&v,sizeof v);}
const char* name(void*p){return p?get<const char*>(get<void*>(p,0),0x50):"";}
void* component(void*e,const char*n){void*h=get<void*>(e,0x1c0);if(!h)return nullptr;void*a=get<void*>(h,0x78);if(!a)return nullptr;uint64_t count=get<uint64_t>(a,0x18);if(count>256)return nullptr;for(uint64_t i=0;i<count;i++){void*p=get<void*>(a,0x20+i*8);if(p&&!strcmp(name(p),n)&&get<void*>(p,0x28)==e)return p;}return nullptr;}
static bool supportedBuild(uintptr_t base){
 static uintptr_t accepted=0;if(base==accepted&&base)return true;
 ConfigSearch::Memory mem;Elf64_Ehdr h{};if(!mem.read(base,&h,sizeof h)||memcmp(h.e_ident,ELFMAG,4)||h.e_ident[EI_CLASS]!=ELFCLASS64||h.e_phnum>100||h.e_phentsize!=sizeof(Elf64_Phdr)||h.e_phoff>65536)return false;
 static const unsigned char expected[]={0x6d,0x85,0xe3,0x14,0x1b,0xcd,0x6b,0x50,0x8f,0x3e,0x85,0x3b,0xab,0x50,0x8c,0xc4,0x07,0x27,0x8e,0xac};
 for(unsigned i=0;i<h.e_phnum;i++){Elf64_Phdr p{};if(!mem.read(base+h.e_phoff+i*sizeof p,&p,sizeof p))return false;if(p.p_type!=PT_NOTE||p.p_memsz>65536)continue;
  for(uint64_t o=0;o+12<=p.p_memsz;){Elf64_Nhdr n{};if(!mem.read(base+p.p_vaddr+o,&n,sizeof n))break;auto align=[](uint64_t v){return (v+3)&~3ULL;};uint64_t total=12+align(n.n_namesz)+align(n.n_descsz);if(total>p.p_memsz-o)break;
   char owner[4]{};unsigned char id[20]{};if(n.n_type==NT_GNU_BUILD_ID&&n.n_namesz==4&&n.n_descsz==20&&mem.read(base+p.p_vaddr+o+12,owner,4)&&!memcmp(owner,"GNU",4)&&mem.read(base+p.p_vaddr+o+12+align(n.n_namesz),id,20)&&!memcmp(id,expected,20)){accepted=base;return true;}o+=total;
  }
 }return false;
}
using Calc=void(*)(void*,void*,void*,void*,void*);
struct Pending {void*entity;void*event;uint32_t id;float amount;int element;std::chrono::steady_clock::time_point time;};
static std::mutex pendingMutex;
static std::unordered_map<void*,Pending> pending;
static Calc originalCalc=nullptr;static uintptr_t hookedBase=0;
// Only the game Tick thread owns these records. Cached managed pointers are
// compared against current entity/ability lists before any restoration access.
struct ParameterRecord{void*entity;uint32_t id;void*ability;uint32_t hash;bool present;float value;};
static std::unordered_map<void*,ParameterRecord> parameters;
static std::atomic<int> overrideEnabled{0},calculated{0};
static void calcHook(void*source,void*target,void*result,void*event,void*method){
 Pending p{};bool ours=false;
 {std::lock_guard<std::mutex> lock(pendingMutex);auto it=pending.find(result);if(it!=pending.end()){
  p=it->second;pending.erase(it);ours=overrideEnabled.load()&&FeatureSession::allowed()&&source==p.entity&&target==p.entity&&event==p.event&&std::chrono::steady_clock::now()-p.time<std::chrono::seconds(5)&&get<uint32_t>(target,0x3f4)==p.id;
 }}
 originalCalc(source,target,result,event,method);
 if(ours&&overrideEnabled.load()&&FeatureSession::allowed()){put<float>(result,0x208,p.amount);put<float>(result,0x164,p.amount);((void(*)(void*,int,void*))(hookedBase+0xD67AE28))(result,p.element,nullptr);calculated++;}
}
static int install(uintptr_t base){
 if(originalCalc){if(base!=hookedBase)return -21;overrideEnabled=1;SafeHooks::want(SafeHooks::Aura,true);return 1;}
 if(!base||!supportedBuild(base)||get<uint32_t>((void*)base,0xD67F08C)!=0xd10783ff||get<uint32_t>((void*)base,0x9BDEF8C)!=0xf81c0ffe)return -20;
 hookedBase=base;
 if(SafeHooks::install(SafeHooks::Aura,(void*)(base+0x9BDEF8C),(void*)calcHook,(void**)&originalCalc)!=0){hookedBase=0;originalCalc=nullptr;return -22;}
 overrideEnabled=1;return 1;
}
// Caller must run on the game thread with a live entity/config; version-specific.
int attack(uintptr_t base,void*e,void*cfg,float amount,int element,bool emit){
 if(!FeatureSession::allowed())return -24;
 if(!base||!e||!std::isfinite(amount)||amount<1||amount>2147483647.f||element<0||element>8||element==6)return -1;
 if(!supportedBuild(base)||get<uint32_t>((void*)base,0xD67F08C)!=0xd10783ff)return -2;
 if(strcmp(name(e),"GHADAKGCNPJ")||(cfg&&strcmp(name(cfg),"HBEHBDOMKLE")))return -3;
 void*c=component(e,"EJKHKEGPOAJ"),*abilityComponent=component(e,"BECIDFFLDKL");if(!c||!abilityComponent)return -4;
#if defined(MODGLASS_MODEL_AURA) && !defined(MODGLASS_LASER_BUTTON_ONLY)
 ConfigSearch::Memory healthMemory;
 if(!LaserHealthAccess::positiveWhenReadable(healthMemory,base,[&]{return ((float(*)(void*,int,void*))(base+0x9622AC0))(c,1010,nullptr);}))return -5;
#elif !defined(MODGLASS_LASER_BUTTON_ONLY)
 auto hp=(float(*)(void*,int,void*))(base+0x9622AC0);float before=hp(c,1010,nullptr);if(!std::isfinite(before)||before<=0)return -5;
#endif
 auto string=(void*(*)(void*,const char*,void*))(base+0x8ED74AC);

 void*actor=get<void*>(abilityComponent,0x180);if(!actor)return -6;
 void*abilities=get<void*>(actor,0x150);if(!abilities)return -6;void*aa=get<void*>(abilities,0x10);int an=get<int>(abilities,0x18);if(!aa||an<0||an>128||uint64_t(an)>get<uint64_t>(aa,0x18))return -6;
 ConfigSearch::Memory configMemory;void*a=nullptr;for(int i=0;i<an;i++){void*v=get<void*>(aa,0x20+i*8);if(!v||get<void*>(v,0x68)!=abilityComponent)continue;void*n=get<void*>(v,0x50);if(!n||get<int>(n,0x10)!=7)continue;const char16_t*chars=(const char16_t*)((char*)n+0x14);if(!memcmp(chars,u"Default",14)){if(!cfg){void*found=(void*)findDamageConfig(configMemory,(uintptr_t)get<void*>(v,0x48));if(!found)continue;cfg=found;}a=v;break;}}
 if(!a)return cfg?-6:-14;
 void*m=nullptr;void*list=get<void*>(a,0x58);if(list){void*array=get<void*>(list,0x10);int n=get<int>(list,0x18);if(array&&n>0&&n<=128&&uint64_t(n)<=get<uint64_t>(array,0x18))m=get<void*>(array,0x20);}
 if(m&&(strcmp(name(m),"EDBJOCODFKM")||get<void*>(m,0x98)!=a))return -7;
 // CrashDamage evaluates the owning ability's dynamic parameter. Final-result
 // float overrides alone can change local effects without changing applied HP.
 // Use the target's own replicated setter, never another monster's ability.
 if(emit){
 if(strcmp(name(a),"PPKBIGPIHBO"))return -15;
 void*damageKey=string(nullptr,"CrashDamageParam",nullptr);
 auto setParameter=(bool(*)(void*,void*,float,bool,void*))(base+0xCCBE0D4);
 if(!damageKey)return -16;
 auto hash=(uint32_t(*)(void*,void*))(base+0xB0EEDFC);
 auto tryGet=(bool(*)(void*,uint32_t,float*,void*))(base+0xF349B24);
 const uint32_t keyHash=hash(damageKey,nullptr);void*parameterMap=get<void*>(a,0x60);float readback=0;
 const bool present=parameterMap&&tryGet(parameterMap,keyHash,&readback,nullptr);
 if(present&&!std::isfinite(readback))return -18;
 if(parameters.find(a)==parameters.end()){
  if(parameters.size()>=512)return -19;
  parameters.emplace(a,ParameterRecord{e,get<uint32_t>(e,0x3f4),a,keyHash,present,readback});
 }
 // The setter returns false when unchanged; that is not an attack failure.
 if(!present||readback!=amount){
  if(!setParameter(a,damageKey,amount,true,nullptr))return -16;
  parameterMap=get<void*>(a,0x60);
  if(!parameterMap||!tryGet(parameterMap,keyHash,&readback,nullptr)||!std::isfinite(readback)||readback!=amount)return -17;
 }
 }
 N64 context{};auto ctor=(void(*)(void*,void*,void*,int,bool,N32,void*))(base+0xBCD3710);ctor(&context,a,m,101891,true,{},nullptr);context.words[7]=1;
 auto position=(Vec3(*)(void*,void*))(base+0x9547AE8);Vec3 p=position(e,nullptr);if(!std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.z))return -8;
 using Factory=void*(*)(void*,void*,void*,void*,N64,N32,Vec3,Vec3,uint32_t,void*,N32,uint32_t,N80,void*);
 auto factory=(Factory)(base+0xD67F08C);void*key=string(nullptr,"",nullptr);
 void*r=factory(e,e,cfg,key,context,{},p,Vec3{},1,nullptr,N32{3,1},0,{},nullptr);if(!r)return -9;
 auto recycle=(void(*)(void*,void*))(base+0xD67BB74);
 if(get<int>(r,0x310)!=1){recycle(r,nullptr);return -10;}
 auto setElement=(void(*)(void*,int,void*))(base+0xD67AE28);setElement(r,element,nullptr);
 void*overrides=get<void*>(r,0xb0);if(!overrides){recycle(r,nullptr);return -11;}
 // Requested pre-calculation overrides; amount effectiveness must be checked by HP.
 // Both nullable overrides are matched to their current getters/setters.
 // Full-chain live test: CrashDamageParam=10000, HP reached zero.
 put<float>(overrides,0x5c,0.f);put<uint32_t>(overrides,0x60,1);
 put<float>(overrides,0x4c,amount);put<uint32_t>(overrides,0x50,1);
#ifndef MODGLASS_MODEL_AURA
 static unsigned logged=0;FILE*f=logged++<32?fopen(GameStoragePaths::esp("ctf_self_event.jsonl"),"a"):nullptr;if(f){fprintf(f,"{\"event\":\"prepared-event\",\"targetId\":%u,\"hpBefore\":%.6f,\"amount\":%.6f,\"element\":%d,\"emit\":%d}\n",get<uint32_t>(e,0x3f4),before,amount,element,emit);fclose(f);}
#endif
 if(!emit){recycle(r,nullptr);return 2;}
 void*poolMethod=get<void*>((void*)base,0x159a7600);if(!poolMethod){recycle(r,nullptr);return -12;}
 auto pool=(void*(*)(void*))(base+0x8fcadd4);void*event=pool(poolMethod);if(!event){recycle(r,nullptr);return -13;}
 auto init=(void(*)(void*,uint32_t,uint32_t,void*,bool,bool,bool,void*))(base+0xd1434b0);uint32_t id=get<uint32_t>(e,0x3f4);init(event,id,id,r,false,false,false,nullptr);
 // Use the complete entry's same source-entity event dispatch; it owns the event/result.
 if(overrideEnabled.load()){
  std::lock_guard<std::mutex> lock(pendingMutex);const auto now=std::chrono::steady_clock::now();
  for(auto it=pending.begin();it!=pending.end();){if(now-it->second.time>=std::chrono::seconds(5))it=pending.erase(it);else ++it;}
  if(pending.size()<64)pending[r]={e,event,id,amount,element,now};
 }
 auto dispatch=(void(*)(void*,void*,uint32_t,void*))(base+0x9538cec);dispatch(e,event,0,nullptr);return 1;
}
}
ATTACK_API int esp_self_attack(uintptr_t base,void*e,void*cfg,float amount,int element){return SelfDamage::attack(base,e,cfg,amount,element,true);}
ATTACK_API uint64_t esp_self_attack_test(uintptr_t base,uintptr_t e,uintptr_t cfg,uint64_t bits,uint64_t element,uint64_t emit){uint32_t b=uint32_t(bits);float amount;memcpy(&amount,&b,4);return uint64_t(int64_t(SelfDamage::attack(base,(void*)e,(void*)cfg,amount,int(element),emit!=0)));}

ATTACK_API int esp_self_install(uintptr_t base){return SelfDamage::install(base);}
ATTACK_API void esp_self_stop(){SelfDamage::overrideEnabled=0;SafeHooks::want(SafeHooks::Aura,false);std::lock_guard<std::mutex> lock(SelfDamage::pendingMutex);SelfDamage::pending.clear();}
ATTACK_API int esp_self_calculated(){return SelfDamage::calculated.load();}
ATTACK_API int esp_game_build_supported(uintptr_t base){return SelfDamage::supportedBuild(base)?1:0;}


namespace SelfDamage {
static bool maintainParameters(uintptr_t base,bool restore){
 if(parameters.empty())return true;
 ConfigSearch::Memory mem;
 auto root=mem.value<uintptr_t>(base+0x158095a0);
 auto world=mem.value<uintptr_t>(root+0x9070);
 auto list=mem.value<uintptr_t>(world+0x180),array=mem.value<uintptr_t>(list+0x10);
 int count=mem.value<int>(list+0x18);
 if(!root||!world||!array||count<0||count>1024||uint64_t(count)>mem.value<uint64_t>(array+0x18))return false;
 std::unordered_map<uintptr_t,uint32_t> live;
 for(int i=0;i<count;i++){auto entity=mem.value<uintptr_t>(array+0x20+i*8);if(entity)live.emplace(entity,mem.value<uint32_t>(entity+0x3f4));}
 for(auto it=parameters.begin();it!=parameters.end();){
  const auto&r=it->second;auto entity=live.find((uintptr_t)r.entity);
  if(entity==live.end()||entity->second!=r.id){it=parameters.erase(it);continue;}
  void*owner=component(r.entity,"BECIDFFLDKL");
  void*actor=owner?get<void*>(owner,0x180):nullptr;void*abilities=actor?get<void*>(actor,0x150):nullptr;
  void*items=abilities?get<void*>(abilities,0x10):nullptr;int n=abilities?get<int>(abilities,0x18):0;
  void*ability=nullptr;
  if(items&&n>=0&&n<=128&&uint64_t(n)<=get<uint64_t>(items,0x18))for(int i=0;i<n;i++){
   void*current=get<void*>(items,0x20+i*8);
   if(current==r.ability&&get<void*>(current,0x68)==owner&&!strcmp(name(current),"PPKBIGPIHBO")){ability=current;break;}
  }
  if(!ability){it=parameters.erase(it);continue;}
  if(!restore){++it;continue;}
  auto map=get<void*>(ability,0x60);
  if(r.present){
   auto string=(void*(*)(void*,const char*,void*))(base+0x8ED74AC);
   auto setter=(bool(*)(void*,void*,float,bool,void*))(base+0xCCBE0D4);
   void*key=string(nullptr,"CrashDamageParam",nullptr);
   if(!key){++it;continue;}
   setter(ability,key,r.value,true,nullptr);
  }else if(map){
   // LHAIJGEEBFA removes this parameter; DMDDHFNIEFJ only tests presence.
   auto remove=(bool(*)(void*,uint32_t,void*))(base+0xF3497FC);remove(map,r.hash,nullptr);
  }
  map=get<void*>(ability,0x60);float value=0;
  auto tryGet=(bool(*)(void*,uint32_t,float*,void*))(base+0xF349B24);
  bool present=map&&tryGet(map,r.hash,&value,nullptr);
  if(present==r.present&&(!present||value==r.value))it=parameters.erase(it);else ++it;
 }
 return parameters.empty();
}
}
// Call on the game thread, after disabling submission/overrides.
ATTACK_API int esp_self_restore_all(uintptr_t base){return SelfDamage::maintainParameters(base,true)?1:0;}
ATTACK_API void esp_self_prune(uintptr_t base){SelfDamage::maintainParameters(base,false);}
