#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <algorithm>
#include <link.h>
#include "config_search.h"

#include "current_combat.h"
#include "mojing_ports.h"

#include "combat_extensions.h"
#include "current_misc.h"
#include "current_spawn.h"



#include "aura_options.h"
#include "aura_target_reader.h"
#include "mojing_profile.h"
#include "reference_features/esp_categories.h"
#include <random>


#include "FeatureSession.hpp"
#include "dobby.h"
#include "safe_hooks.h"
#define API extern "C" __attribute__((visibility("default")))
extern "C" {
void esp_enable();void esp_disable();int esp_frames();int esp_install_android_surface();
void esp_damage_config(float*);void esp_damage_set(int,int,int,float,float);void esp_damage_stats(int,int,int);
int esp_chest_guard_center(float*);void esp_chest_guard_aura(int,float,float,float);
int esp_damage_element_get();int esp_damage_second_element_get();
int esp_game_build_supported(uintptr_t);int esp_self_install(uintptr_t);
int esp_self_attack(uintptr_t,void*,void*,float,int);void esp_self_stop();
int esp_self_restore_all(uintptr_t);void esp_self_prune(uintptr_t);int esp_self_calculated();
}
namespace NativeRuntime {
using Clock=std::chrono::steady_clock;
struct Vec3{float x,y,z;};
struct Hit{uint32_t id;Clock::time_point at;};
struct State{
 std::atomic<int> starting{0},running{0},touches{0},submitted{0},damageErrors{0},samples{0},entities{0},errors{0};
 std::atomic<bool> cleanupRequested{false};
 uintptr_t base=0,player=0;uint32_t playerId=0;
 void(*originalTick)(void*,void*)=nullptr;
 bool active=false,loop=false,guarded=false,cleanupPending=false,wasLicensed=false;
 AuraTarget::AttackSelection hud;
 size_t cursor=0;std::unordered_map<uintptr_t,Hit> hits;std::unordered_set<uintptr_t> inside;
 Clock::time_point scanned{},pruned{},cleanupAt{};
};
static State& state(){static State s;return s;}

static int locate(dl_phdr_info* info,size_t,void* data){if(info->dlpi_name&&strstr(info->dlpi_name,"/libyuanshen.so")){*(uintptr_t*)data=info->dlpi_addr;return 1;}return 0;}
static bool classIs(ConfigSearch::Memory&m,uintptr_t object,const char* wanted){
 auto klass=m.value<uintptr_t>(object);auto name=m.value<uintptr_t>(klass+0x50);char text[128]{};
 return object&&m.read(name,text,127)&&!strcmp(text,wanted);
}
static uintptr_t combat(ConfigSearch::Memory&m,uintptr_t e){
 auto holder=m.value<uintptr_t>(e+0x1c0),array=m.value<uintptr_t>(holder+0x78);auto n=m.value<uint64_t>(array+0x18);
 if(!array||n>256)return 0;
 for(uint64_t i=0;i<n;i++){auto c=m.value<uintptr_t>(array+0x20+i*8);if(c&&m.value<uintptr_t>(c+0x28)==e&&classIs(m,c,"EJKHKEGPOAJ"))return c;}return 0;
}
static void reset(){AuraTarget::clear(0);auto&s=state();s.hud.clear();esp_self_stop();s.hits.clear();s.inside.clear();s.active=false;s.player=0;s.playerId=0;s.cleanupPending=true;esp_damage_stats(0,s.submitted,s.damageErrors);}
static bool cleanup(Clock::time_point now){auto&s=state();if(!s.cleanupPending)return true;
 if(now-s.cleanupAt<std::chrono::milliseconds(250))return false;s.cleanupAt=now;
 s.cleanupPending=esp_self_restore_all(s.base)!=1;return !s.cleanupPending;
}
static void scan(const float*cfg,Clock::time_point now){
 auto&s=state();ConfigSearch::Memory m;
 auto globals=m.value<uintptr_t>(s.base+0x158095a0),world=m.value<uintptr_t>(globals+0x9070);
 auto list=m.value<uintptr_t>(world+0x180),array=m.value<uintptr_t>(list+0x10);int n=m.value<int>(list+0x18);
 if(!globals||!world||!array||n<0||n>65536||uint64_t(n)>m.value<uint64_t>(array+0x18)){s.errors++;return;}
 const auto currentId=m.value<uint32_t>(world+0x2a8);uintptr_t player=0;
 for(int i=0;i<n;i++){auto e=m.value<uintptr_t>(array+0x20+i*8);if(e&&m.value<uint32_t>(e+0x3f4)==currentId){player=e;break;}}
 if(!player){if(s.active)reset();return;}
 if(s.active&&(s.player!=player||s.playerId!=currentId)){reset();return;}
 float guardCenter[3]{};bool guarded=esp_chest_guard_center(guardCenter)!=0;
 if(s.active&&(s.loop!=(cfg[1]!=0)||s.guarded!=guarded)){s.hits.clear();s.inside.clear();}
 auto position=(Vec3(*)(void*,void*))(s.base+0x9547AE8);
 auto hp=(float(*)(void*,int,void*))(s.base+0x9622AC0);
 Vec3 origin=guarded?Vec3{guardCenter[0],guardCenter[1],guardCenter[2]}:position((void*)player,nullptr);
 if(!std::isfinite(origin.x)||!std::isfinite(origin.y)||!std::isfinite(origin.z))return;
 if(!s.active){int rc=esp_self_install(s.base);if(rc!=1){s.damageErrors++;{}if(guarded)esp_chest_guard_aura(0,0,0,0);else esp_damage_set(0,cfg[1]!=0,int(cfg[2]),cfg[3],cfg[4]);reset();return;}}
 s.active=true;s.loop=cfg[1]!=0;s.guarded=guarded;s.player=player;s.playerId=currentId;
 std::unordered_set<uintptr_t> inside;int nearby=0,attempts=0;
 std::vector<AuraTarget::Candidate> hudCandidates;s.hud.context(world,player);
 const Vec3 hudOrigin=guarded?position((void*)player,nullptr):origin;
 int submittedTargets=0;auto aura=AuraOptions::config(0);aura.fixedDamage=cfg[2];aura.primary=esp_damage_element_get();aura.secondary=esp_damage_second_element_get();
 if(aura.randomElement&&!aura.mask)s.hud.clear();
 static thread_local std::mt19937 generator(uint32_t(Clock::now().time_since_epoch().count()));
 const size_t start=n?s.cursor%size_t(n):0;
 for(int step=0;step<n;step++){
  const int index=int((start+size_t(step))%size_t(n));auto e=m.value<uintptr_t>(array+0x20+index*8);
  if(!e||e==player||!classIs(m,e,"GHADAKGCNPJ"))continue;
  Vec3 p=position((void*)e,nullptr);float dx=p.x-origin.x,dy=p.y-origin.y,dz=p.z-origin.z;
  float distance=std::sqrt(dx*dx+dy*dy+dz*dz);
  if(!std::isfinite(distance)||distance>cfg[3]+(s.inside.count(e)?0.5f:0.f))continue;
  auto c=combat(m,e);float current=c?hp((void*)c,1010,nullptr):0;if(!std::isfinite(current)||current<=0)continue;
  inside.insert(e);nearby++;auto id=m.value<uint32_t>(e+0x3f4);
  if(distance<=cfg[3]){
   float hx=p.x-hudOrigin.x,hy=p.y-hudOrigin.y,hz=p.z-hudOrigin.z;
   hudCandidates.push_back({e,id,m.value<uint32_t>(e+MojingProfile::configId),std::sqrt(hx*hx+hy*hy+hz*hz)});
  }
  auto hit=s.hits.find(e);bool due=hit==s.hits.end()||hit->second.id!=id||(s.loop&&std::chrono::duration<float>(now-hit->second.at).count()>=1.f/cfg[4]);
  if(!due||distance>cfg[3]||!AuraOptions::capacity(submittedTargets,aura.limit))continue;
  auto selected=AuraOptions::sample(aura,generator);if(!selected.usable)continue;
  s.cursor=(size_t(index)+1)%size_t(n);int rc=1;
  for(int part=0;part<selected.parts;part++){attempts++;rc=esp_self_attack(s.base,(void*)e,nullptr,selected.damage/selected.parts,part?selected.secondary:selected.primary);if(rc!=1)break;s.submitted++;}
  if(rc==1){if(submittedTargets==0)s.hud.beginBatch();s.hits[e]={id,now};submittedTargets++;
   float hx=p.x-hudOrigin.x,hy=p.y-hudOrigin.y,hz=p.z-hudOrigin.z;
   s.hud.submitted({e,id,m.value<uint32_t>(e+MojingProfile::configId),std::sqrt(hx*hx+hy*hy+hz*hz)});
  }else{s.hud.remove(e,id);s.damageErrors++;if(s.damageErrors<=10){}}

 }
 for(auto it=s.hits.begin();it!=s.hits.end();)if(!inside.count(it->first))it=s.hits.erase(it);else ++it;
 auto hudView=s.hud.refresh(hudCandidates,[&](const AuraTarget::Candidate& c,const AuraTarget::View* identity){
  auto view=AuraTarget::read(m,s.base,c.entity,c.runtime,c.config,c.distance,MojingProfile::objectName,MojingProfile::gameObject,identity);
  if(view.fallback.empty())if(const char* label=EspCategories::name(c.config))view.fallback=label;
  return view;
 });
 AuraTarget::publish(0,std::move(hudView));
 s.inside.swap(inside);s.samples++;s.entities=n;esp_damage_stats(nearby,s.submitted,s.damageErrors);
 if(now-s.pruned>=std::chrono::seconds(5)){s.pruned=now;esp_self_prune(s.base);}
}

}
