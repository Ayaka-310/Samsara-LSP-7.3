#include "combat_extensions.h"
#include "combat_extensions_policy.h"
#include "combat_extensions_profile.h"
#include "current_components.h"
#include "current_combat.h"
#include "config_search.h"
#include "FeatureSession.hpp"
#include "reference_features/esp_categories.h"
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <cctype>
#include <cstdio>
#include <string>
#include <vector>
extern "C" int esp_game_build_supported(uintptr_t);
namespace CombatExtensions {
namespace P=ExtensionProfile;
using Clock=std::chrono::steady_clock;
struct V{float x,y,z;};
struct State{uint32_t name,path,fullPath;float normalized,length,speed,multiplier;uint32_t tag;int loop;};
static_assert(sizeof(State)==36);
struct ElementResult{uint32_t first,second;float quantity;V gauge;};
static_assert(sizeof(ElementResult)==24);
std::atomic<bool> wanted[FeatureCount]{};
std::atomic<float> values[OptionCount]{};
std::atomic<uint64_t> counters[FeatureCount]{};
std::atomic<int> states[FeatureCount]{};
std::atomic<uintptr_t> module{0};
std::atomic<bool> ready{false};
struct Defaults{Defaults(){for(int i=0;i<OptionCount;i++)values[i]=ExtensionPolicy::defaults[i];}} defaults;
uintptr_t animator=0,animatorNative=0,animatorOwner=0;
uint32_t animatorId=0;float originalSpeed=1,lastSpeed=1;
uint64_t scannedAt=0,destroyAt=0,particleAt=0,applyAt=0;
unsigned elementSequence=0,scanCursor=0;
uint64_t now(){return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count();}
template<class F>F fn(uintptr_t rva){return reinterpret_cast<F>(module.load()+rva);}
bool cls(ConfigSearch::Memory&m,uintptr_t p,const char*name){
 if(!p)return false;char text[96]{};
 return m.read(m.value<uintptr_t>(m.value<uintptr_t>(p)+P::className),text,sizeof(text)-1)&&!strcmp(text,name);
}
bool live(ConfigSearch::Memory&m,uintptr_t p,const char*name){return cls(m,p,name)&&m.value<uintptr_t>(p+0x10);}
bool valid(V p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z)&&fabsf(p.x)<1e6f&&fabsf(p.y)<1e6f&&fabsf(p.z)<1e6f;}
float distance(V a,V b){return hypotf(hypotf(a.x-b.x,a.y-b.y),a.z-b.z);}
std::string name(ConfigSearch::Memory&m,uintptr_t object){
 auto s=fn<uintptr_t(*)(void*,void*)>(P::objectName)((void*)object,nullptr);
 if(!s)return {};int n=m.value<int>(s+0x10);if(n<1||n>256)return {};
 std::u16string wide(n,0);if(!m.read(s+0x14,wide.data(),n*2))return {};
 std::string out;for(auto c:wide)out+=c<128?char(std::tolower(static_cast<unsigned char>(c))):'?';return out;
}
bool owns(ConfigSearch::Memory&m,uintptr_t object,uintptr_t actor){
 return object&&actor&&CurrentComponents::same(m.value<uintptr_t>(object+P::componentOwner),actor);
}
uintptr_t component(ConfigSearch::Memory&m,uintptr_t actor){
 auto p=fn<uintptr_t(*)(void*,void*)>(P::elementComponent)((void*)actor,nullptr);
 return cls(m,p,"GAPLHHHOFAE")&&owns(m,p,actor)?p:0;
}
bool enabled(int i){return i>=0&&i<FeatureCount&&wanted[i].load();}
void set(int i,bool value){if(i<0||i>=FeatureCount||(value&&!FeatureSession::allowed()))return;wanted[i]=value;states[i]=0;}
float option(int i){return i>=0&&i<OptionCount?values[i].load():0;}
void configure(int i,float v){if(i>=0&&i<OptionCount&&std::isfinite(v))values[i]=ExtensionPolicy::clamp(i,v);}
uint64_t calls(int i){return i>=0&&i<FeatureCount?counters[i].load():0;}
void stop(){for(auto&v:wanted)v=false;}
bool needsAttack(){return ready.load()&&(wanted[MultiAttack]||wanted[AttackElement]);}
void attack(void*self,uint32_t id,void*event,bool forced,void*context,void*method,Attack original){
 static thread_local bool nested=false;
 if(nested||!ready||!FeatureSession::allowed()||!needsAttack()){original(self,id,event,forced,context,method);return;}
 ConfigSearch::Memory m;
 auto avatar=fn<uintptr_t(*)(void*)>(P::player)(nullptr);
 const auto localId=m.value<uint32_t>(avatar+P::runtimeId);
 const bool local=cls(m,avatar,"PECHLEKMHDF")&&localId&&owns(m,(uintptr_t)self,avatar)&&cls(m,(uintptr_t)event,"PKJCFJJJJEC");
 auto root=m.value<uintptr_t>(module+P::globals),world=m.value<uintptr_t>(root+P::world);
 auto target=local&&cls(m,world,"LFEMMJADHPE")?fn<uintptr_t(*)(uintptr_t,uint32_t,void*)>(P::entityById)(world,id,nullptr):0;
 bool other=target&&id!=localId&&!CurrentComponents::same(target,avatar);
 int n=ExtensionPolicy::repeats(wanted[MultiAttack],local,other,int(values[Repeats].load()));
 nested=true;
 for(int i=0;i<n;i++){
  // A callback can unload or replace its target. Revalidate before each repetition.
  if(i&&(!wanted[MultiAttack]||!FeatureSession::allowed()||
     fn<uintptr_t(*)(uintptr_t,uint32_t,void*)>(P::entityById)(world,id,nullptr)!=target||
     !owns(m,(uintptr_t)self,avatar)))break;
  if(local&&other&&wanted[AttackElement]&&FeatureSession::allowed()){
   int e=int(values[Element].load());
   if(values[RandomElement]!=0){static thread_local uint32_t random=0x9e3779b9;random^=random<<13;random^=random>>17;random^=random<<5;e=1+random%8;}
   if(e>0){fn<void(*)(void*,int,void*)>(P::setElement)(event,e,nullptr);counters[AttackElement]++;states[AttackElement]=1;}
  }
  original(self,id,event,forced,context,method);
  if(i){counters[MultiAttack]++;states[MultiAttack]=1;}
 }
 nested=false;
}
void restore(ConfigSearch::Memory&m){
 if(animator&&live(m,animator,"Animator")&&m.value<uintptr_t>(animator+0x10)==animatorNative){
  float current=fn<float(*)(void*,void*)>(P::getSpeed)((void*)animator,nullptr);
  // Avoid overwriting a new game-owned value after an unrelated state change.
  if(std::isfinite(current)&&fabsf(current-lastSpeed)<.001f)
   fn<void(*)(void*,float,void*)>(P::setSpeed)((void*)animator,originalSpeed,nullptr);
 }
 animator=animatorNative=animatorOwner=0;animatorId=0;
}
void speed(ConfigSearch::Memory&m,uintptr_t avatar){
 if(!wanted[AttackSpeed]&&!wanted[CharacterSpeed]){restore(m);return;}
 auto next=m.value<uintptr_t>(avatar+P::animator);
 if(!avatar||!live(m,next,"Animator")){restore(m);states[AttackSpeed]=states[CharacterSpeed]=2;return;}
 auto id=m.value<uint32_t>(avatar+P::runtimeId);auto native=m.value<uintptr_t>(next+0x10);
 if(next!=animator||native!=animatorNative||avatar!=animatorOwner||id!=animatorId){
  restore(m);float current=fn<float(*)(void*,void*)>(P::getSpeed)((void*)next,nullptr);
  if(!ExtensionPolicy::validSpeed(current))return;
  animator=next;animatorNative=native;animatorOwner=avatar;animatorId=id;originalSpeed=lastSpeed=current;
 }
 float current=fn<float(*)(void*,void*)>(P::getSpeed)((void*)animator,nullptr);
 if(!ExtensionPolicy::validSpeed(current))return;
 if(fabsf(current-lastSpeed)>.001f)originalSpeed=current;
 bool inAttack=false;
 if(wanted[AttackSpeed]){
  auto s=fn<State(*)(void*,int,void*)>(P::getState)((void*)animator,0,nullptr);
  inAttack=ExtensionPolicy::attackState(s.tag,s.length)&&std::isfinite(s.normalized);
  states[AttackSpeed]=inAttack?1:3;
 }
 const float desired=ExtensionPolicy::speed(wanted[CharacterSpeed],values[CharacterFactor],wanted[AttackSpeed],values[AttackFactor],inAttack,originalSpeed);
 if(current!=desired){fn<void(*)(void*,float,void*)>(P::setSpeed)((void*)animator,desired,nullptr);if(wanted[AttackSpeed]&&inAttack)counters[AttackSpeed]++;else if(wanted[CharacterSpeed])counters[CharacterSpeed]++;}
 lastSpeed=desired;if(wanted[CharacterSpeed])states[CharacterSpeed]=1;
}
bool mineral(unsigned config){
 int i=EspCategories::find(config);if(i<0||EspCategories::items[i].group!=2)return false;
 std::string n=EspCategories::items[i].name;
 const char*keys[]={"矿","铁","水晶","石珀","夜泊石","紫晶","萃凝晶","万相石","虹滴晶"};
 for(auto key:keys)if(n.find(key)!=std::string::npos)return true;return false;
}
bool selected(ConfigSearch::Memory&m,uintptr_t entity,unsigned config,unsigned type,unsigned mask){
 if((mask&1)&&mineral(config))return true;
 if((mask&4)&&(type==10||type==36||type==37))return true;
 if(!(mask&26))return false;
 auto object=m.value<uintptr_t>(entity+P::gameObject);if(!live(m,object,"GameObject"))return false;
 auto n=name(m,object);
 if((mask&2)&&(n.find("crate")!=n.npos||n.find("box")!=n.npos||n.find("pot")!=n.npos))return true;
 if((mask&8)&&(n.find("rock")!=n.npos||n.find("stone")!=n.npos))return true;
 return (mask&16)&&(n.find("barrel")!=n.npos||n.find("bomb")!=n.npos||n.find("explosive")!=n.npos);
}
unsigned destroy(ConfigSearch::Memory&m,uintptr_t entity){
 auto c=component(m,entity);if(!c)return 0;
 auto list=m.value<uintptr_t>(c+P::parts),array=m.value<uintptr_t>(list+0x10);
 int n=m.value<int>(list+0x18);if(!array||n<1||n>128||uint64_t(n)>m.value<uint64_t>(array+0x18))return 0;
 unsigned used=0;
 for(int i=0;i<n&&used<8&&wanted[AutoDestroy]&&FeatureSession::allowed();i++){
  if(m.value<uintptr_t>(c+P::parts)!=list||m.value<uintptr_t>(list+0x10)!=array||m.value<int>(list+0x18)!=n)break;
  auto part=array+0x20+i*0x20;
  if(!(m.value<uint8_t>(part+0x18)&1)||!m.value<uintptr_t>(part))continue;
  auto modifier=m.value<uintptr_t>(part+8);
  auto cfg=m.value<uintptr_t>(modifier+P::modifierConfig);
  if(!cls(m,modifier,"EDBJOCODFKM")||!cls(m,cfg,"NPJPFOHEDKL")||m.value<uint8_t>(cfg+P::destructible)!=1)continue;
  fn<void(*)(void*,int,float,void*)>(P::damagePart)((void*)c,i,1000.f,nullptr);used++;counters[AutoDestroy]++;
 }
 return used;
}
void apply(ConfigSearch::Memory&m,uintptr_t entity,uint32_t source,V position){
 auto c=component(m,entity);if(!c)return;
 position=fn<V(*)(V,void*)>(P::worldPosition)(position,nullptr);if(!valid(position))return;
 const int pairs[8][2]={{0,0},{2,3},{2,1},{1,5},{1,4},{4,2},{4,5},{1,3}};
 int combo=int(values[ApplyCombo].load()),e=int(values[ApplyElement].load()),count=combo?2:1;
 if(!combo&&values[ApplyRotate]!=0)e=1+(elementSequence++%8);
 for(int i=0;i<count&&wanted[ElementApply]&&FeatureSession::allowed();i++){
  ElementResult result=fn<ElementResult(*)(void*,int,int,void*,float,uint32_t,void*,float,V,void*,void*,void*)>(P::applyElement)(
   (void*)c,combo?pairs[combo][i]:e,1,nullptr,values[ApplyQuantity],source,nullptr,values[ApplyLevel],position,nullptr,nullptr,nullptr);
  (void)result;counters[ElementApply]++;states[ElementApply]=1;
 }
}
void moveParticle(ConfigSearch::Memory&m,uintptr_t entity,V position,V destination){
 auto transform=m.value<uintptr_t>(entity+P::transform);if(!live(m,transform,"Transform"))return;
 V render{};fn<void(*)(void*,V*,void*)>(P::renderPosition)((void*)transform,&render,nullptr);if(!valid(render))return;
 V local{render.x+destination.x-position.x,render.y+destination.y-position.y,render.z+destination.z-position.z};
 fn<void(*)(void*,V,V,bool,void*)>(P::moveEntity)((void*)entity,local,destination,true,nullptr);
 counters[Particle]++;states[Particle]=1;
}
bool prepare(uintptr_t base){
 if(ready)return module==base;
 module=base;ConfigSearch::Memory m;bool ok=esp_game_build_supported(base);
 for(auto e:P::entries)for(unsigned i=0;i<4&&ok;i++)ok=m.value<uint32_t>(base+e.rva+i*4)==e.words[i];
 ready=ok;return ok;
}
bool destroySelected(uintptr_t entity){
 if(!ready||!wanted[AutoDestroy]||!FeatureSession::allowed())return false;
 ConfigSearch::Memory m;if(!cls(m,entity,"IEICPOPOLNE"))return false;
 auto avatar=fn<uintptr_t(*)(void*)>(P::player)(nullptr);if(!cls(m,avatar,"PECHLEKMHDF"))return false;
 V a=fn<V(*)(void*,void*)>(P::position)((void*)avatar,nullptr),b=fn<V(*)(void*,void*)>(P::position)((void*)entity,nullptr);
 return valid(a)&&valid(b)&&distance(a,b)<=values[DestroyRange]&&selected(m,entity,m.value<unsigned>(entity+P::configId),m.value<unsigned>(entity+P::entityType),unsigned(values[DestroyMask].load()));
}
void tick(uintptr_t base,bool allowed){
 bool any=false;for(auto&v:wanted)any|=v.load();if(!allowed){stop();any=false;}
 if(!any&&!animator)return;
 module=base;ConfigSearch::Memory m;
 if(!ready){
  bool ok=prepare(base);
  if(!ok){for(int i=0;i<FeatureCount;i++)if(wanted[i]){states[i]=-1;wanted[i]=false;}return;}
  ready=true;
 }
 if(!any){restore(m);return;}
 auto avatar=fn<uintptr_t(*)(void*)>(P::player)(nullptr);
 if(!cls(m,avatar,"PECHLEKMHDF")||!m.value<uint32_t>(avatar+P::runtimeId))avatar=0;
 speed(m,avatar);
 for(int i=0;i<2;i++)if(wanted[i]&&esp_combat_status(1)<0){states[i]=-2;wanted[i]=false;}
 if(!avatar){for(int i=0;i<FeatureCount;i++)if(wanted[i])states[i]=2;return;}
 uint64_t time=now();if(time-scannedAt<100)return;scannedAt=time;
 bool doDestroy=wanted[AutoDestroy]&&time-destroyAt>=uint64_t(values[DestroyInterval].load());
 bool doParticle=wanted[Particle]&&time-particleAt>=500;
 bool doApply=wanted[ElementApply]&&time-applyAt>=uint64_t(values[ApplyInterval].load());
 if(!doDestroy&&!doParticle&&!doApply)return;
 if(doDestroy){destroyAt=time;states[AutoDestroy]=4;}if(doParticle){particleAt=time;states[Particle]=4;}if(doApply){applyAt=time;states[ElementApply]=4;}
 auto root=m.value<uintptr_t>(base+P::globals),world=m.value<uintptr_t>(root+P::world);
 if(!cls(m,world,"LFEMMJADHPE"))return;
 auto list=m.value<uintptr_t>(world+P::entities),array=m.value<uintptr_t>(list+0x10);int n=m.value<int>(list+0x18);
 if(!array||n<0||n>65536||uint64_t(n)>m.value<uint64_t>(array+0x18))return;
 V position=fn<V(*)(void*,void*)>(P::position)((void*)avatar,nullptr);if(!valid(position))return;
 uint32_t source=m.value<uint32_t>(avatar+P::runtimeId);
 if(doApply&&values[ApplySelf]!=0)apply(m,avatar,source,position);
 uintptr_t nearest=0;V nearestPosition{};float nearestDistance=values[ParticleRange];unsigned destroyed=0,applied=0,moved=0;
 // Rotate a bounded slice so large live lists remain responsive and fair.
 const unsigned rows=std::min(unsigned(n),4096u),start=n?scanCursor%unsigned(n):0;
 for(unsigned row=0;row<rows;row++){
  if(!allowed||!FeatureSession::allowed())break;
  if(m.value<uintptr_t>(list+0x10)!=array)break;
  auto e=m.value<uintptr_t>(array+0x20+((start+row)%unsigned(n))*8);
  if(!e||CurrentComponents::same(e,avatar))continue;
  bool gadget=cls(m,e,"IEICPOPOLNE"),enemy=cls(m,e,"GHADAKGCNPJ"),remote=cls(m,e,"PECHLEKMHDF");
  if(!gadget&&!enemy&&!remote)continue;
  auto type=m.value<unsigned>(e+P::entityType),config=m.value<unsigned>(e+P::configId);
  V at=fn<V(*)(void*,void*)>(P::position)((void*)e,nullptr);if(!valid(at))continue;
  float d=distance(at,position);if(!std::isfinite(d))continue;
  if(doParticle&&wanted[Particle]&&gadget&&type==P::energyBall&&d>=1&&d<=values[ParticleRange]){
   if(values[ParticleMode]==1){if(d<nearestDistance){nearest=e;nearestPosition=at;nearestDistance=d;}}
   else if(moved<16){moveParticle(m,e,at,position);moved++;}
  }
  if(doDestroy&&wanted[AutoDestroy]&&gadget&&destroyed<16&&d<=values[DestroyRange]&&selected(m,e,config,type,unsigned(values[DestroyMask].load())))destroyed+=destroy(m,e);
  if(doApply&&wanted[ElementApply]&&((enemy&&values[ApplyEnemies]!=0)||(remote&&values[ApplyRemote]!=0))&&applied<16&&d<=values[ApplyRange]){apply(m,e,source,at);applied++;}
 }
 scanCursor=n?(start+rows)%unsigned(n):0;
 if(nearest&&wanted[Particle]&&values[ParticleMode]==1){
  // Execute on this game tick; no queued teleport can survive disabling the switch.
  fn<void(*)(V,void*)>(P::teleport)(nearestPosition,nullptr);counters[Particle]++;states[Particle]=1;
 }
 if(destroyed)states[AutoDestroy]=1;
}
const char*status(int i){
 if(i<0||i>=FeatureCount)return "";
 if(states[i]==-1)return "版本或指令不匹配";
 if(states[i]==-2)return "攻击钩子安装失败";
 if(!wanted[i])return "已关闭";
 switch(states[i].load()){case 1:return "调用中，效果待实测";case 2:return "等待站场角色";case 3:return "等待适用攻击动画";case 4:return "扫描中，等待匹配目标";default:return ready?"等待游戏调用":"准备中";}
}
}
