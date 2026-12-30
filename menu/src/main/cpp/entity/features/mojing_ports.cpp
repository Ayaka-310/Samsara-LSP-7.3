#include "mojing_ports.h"
#include "mojing_policy.h"
#include "aura_options.h"
#include "aura_history.h"
#include "aura_target_reader.h"
#include <random>
#include "mojing_profile.h"
#include "mojing_random_ids.h"
#include "mojing_packet.h"
#include "current_components.h"
#include "current_combat.h"
#include "current_teleport.h"
#include "teleport_coordinates.h"
#include "combat_extensions.h"
#include "config_search.h"
#include "reference_features/esp_categories.h"
#include "FeatureSession.hpp"
#include "dobby.h"
#include "safe_hooks.h"
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cctype>
#include <cstdlib>
#include <deque>
#include <map>
#include <mutex>
#include <set>
#include <algorithm>
#include <unistd.h>
extern "C" int esp_game_build_supported(uintptr_t);
extern "C" int esp_combat_stick_install();
extern "C" int esp_combat_dialog_visible();
extern "C" int esp_silent_port_transport(uintptr_t);
namespace MojingPorts {
namespace P=MojingProfile;
AuraTarget::AttackSelection auraHud;
using V=Point;
using Clock=std::chrono::steady_clock;
struct Rect{float x,y,w,h;};
std::atomic<bool> flags[FeatureCount]{};
std::atomic<float> options[OptionCount]{};
std::atomic<int> state[FeatureCount]{};
std::atomic<uint64_t> counts[FeatureCount]{};
std::atomic<uintptr_t> module{0},local{0};
std::atomic<uint32_t> localId{0};
std::atomic<float> selfRotation[3]{};
std::atomic<bool> flying{false},ascending{false},descending{false};
std::atomic<bool> ready{false};bool previousRun=false,staminaPrevious=false;
uint32_t staminaOwner=0,rng=0x9e3779b9;
uint64_t scanAt=0,worldAt=0,auraAt=0,weatherAt=0,clockUntil=0,visualAt=0;
unsigned scanCursor=0,seenEntities=0;
float angle=0;
std::mutex mutex;
Drawing drawSettings;
std::vector<Label> shown;
std::deque<std::pair<uintptr_t,uint32_t>> auraQueue;
AuraOptions::History auraHistory;std::atomic<bool> auraHistoryClear{false};
static thread_local std::mt19937 auraGenerator(uint32_t(Clock::now().time_since_epoch().count()));
struct ElementPending{uint32_t id;int element;uint64_t until;};
std::mutex elementMutex;std::deque<ElementPending> pendingElements;
struct TransformRecord{uintptr_t owner,native;uint32_t id;V original,last;};
std::map<uintptr_t,TransformRecord> scales,rotations;
struct FreezeRecord{uintptr_t owner,native;uint32_t id;float original;};
std::map<uintptr_t,FreezeRecord> frozen;
uintptr_t ratioOwner=0,ratioMotion=0,ditherCamera=0,ditherNative=0;
uint32_t ratioId=0;float ratioOriginal=1,ratioLast=1,ditherOriginal=1,timeOriginal=1,timeLast=1;bool timeApplied=false;
std::atomic<bool> spawnVariant{false},spawnRandom{true},volumeKeys{false};
std::atomic<int> frameLimit{60};
std::atomic<uint64_t> publishedAt{0};
std::vector<uint32_t> spawnIds;unsigned spawnCursor=0;uint32_t spawnRng=0x9e3779b9;
std::vector<Point> route;int selectedRoute=-1;std::string routeStatus="请读取路线文件";
struct Job{int op;uintptr_t entity=0;uint32_t id=0;V point{};};
std::deque<Job> jobs;
std::atomic<int> aimMode{0};
bool cls(ConfigSearch::Memory&,uintptr_t,const char*);
using PartDamage=void(*)(void*,int,float,void*);PartDamage originalPartDamage=nullptr;
void damageFloor(void*self,int index,float amount,void*method){
 if(flags[DestroyFloor]&&ready&&FeatureSession::allowed()){
  ConfigSearch::Memory m;auto p=(uintptr_t)self;
  if(cls(m,p,"GAPLHHHOFAE")&&CombatExtensions::destroySelected(m.value<uintptr_t>(p+P::componentOwner))&&std::isfinite(amount)&&amount<1000){
   amount=1000;counts[DestroyFloor]++;state[DestroyFloor]=1;
  }
 }
 originalPartDamage(self,index,amount,method);
}
struct Init{Init(){for(int i=0;i<OptionCount;i++)options[i]=MojingPolicy::defaults[i];}} init;
uint64_t now(){return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count();}
template<class F>F fn(uintptr_t r){return reinterpret_cast<F>(module.load()+r);}
bool cls(ConfigSearch::Memory&m,uintptr_t p,const char*n){
 if(!p)return false;char text[128]{};
 return m.read(m.value<uintptr_t>(m.value<uintptr_t>(p)+P::className),text,sizeof(text)-1)&&!strcmp(text,n);
}
bool live(ConfigSearch::Memory&m,uintptr_t p,const char*n){return cls(m,p,n)&&m.value<uintptr_t>(p+0x10);}
bool valid(V p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z)&&fabsf(p.x)<=1e6f&&fabsf(p.y)<=1e6f&&fabsf(p.z)<=1e6f;}
float distance(V a,V b){return hypotf(hypotf(a.x-b.x,a.y-b.y),a.z-b.z);}
bool equal(V a,V b){return distance(a,b)<.001f;}
std::string text(ConfigSearch::Memory&m,uintptr_t p){
 int n=m.value<int>(p+0x10);if(!p||n<1||n>256)return {};
 std::u16string wide(n,0);if(!m.read(p+0x14,wide.data(),n*2))return {};
 std::string out;for(auto c:wide)out+=c<128?char(std::tolower(static_cast<unsigned char>(c))):'?';return out;
}
std::string name(ConfigSearch::Memory&m,uintptr_t p){return text(m,fn<uintptr_t(*)(void*,void*)>(P::objectName)((void*)p,nullptr));}
uintptr_t managed(const std::string&s){return fn<uintptr_t(*)(void*,const char*,void*)>(P::string)(nullptr,s.c_str(),nullptr);}
uintptr_t type(const char*n){return fn<uintptr_t(*)(void*,void*)>(P::type)((void*)managed(n),nullptr);}
void putFloat(uintptr_t p,float v){std::memcpy((void*)p,&v,sizeof v);}
bool enabled(int i){return i>=0&&i<FeatureCount&&flags[i].load();}
void set(int i,bool v){if(i<0||i>=FeatureCount||(v&&!FeatureSession::allowed()))return;flags[i]=v;state[i]=0;if(i==OriginalAura&&!v){auraHistoryClear=true;std::lock_guard<std::mutex>lock(elementMutex);pendingElements.clear();}}
float option(int i){return i>=0&&i<OptionCount?options[i].load():0;}
void configure(int i,float v){if(i>=0&&i<OptionCount&&std::isfinite(v))options[i]=MojingPolicy::normalized(i,v);}
uint64_t calls(int i){return i>=0&&i<FeatureCount?counts[i].load():0;}
Drawing drawing(){std::lock_guard<std::mutex>lock(mutex);return drawSettings;}
void configureDrawing(const Drawing&v){std::lock_guard<std::mutex>lock(mutex);drawSettings=v;drawSettings.range=std::isfinite(v.range)?std::clamp(v.range,1.f,5000.f):200;drawSettings.origin=std::clamp(v.origin,0,2);drawSettings.iconScale=std::isfinite(v.iconScale)?std::clamp(v.iconScale,.25f,4.f):1;drawSettings.countX=std::clamp(v.countX,0.f,1.f);drawSettings.countY=std::clamp(v.countY,0.f,1.f);}
std::vector<Label> labels(){if(now()-publishedAt.load()>1500)return {};std::lock_guard<std::mutex>lock(mutex);return shown;}
unsigned listed(){std::lock_guard<std::mutex>lock(mutex);return seenEntities;}
void stopSpawn(){if(spawnVariant.exchange(false))SpawnRuntime::stopLoop();}
void stop(){for(auto&v:flags)v=false;flying=ascending=descending=false;aimMode=0;volumeKeys=false;stopSpawn();{std::lock_guard<std::mutex>lock(mutex);drawSettings.enabled=false;drawSettings.routeMarkers=false;jobs.clear();shown.clear();}{std::lock_guard<std::mutex>lock(elementMutex);pendingElements.clear();}}
bool needsMotion(){return flags[Stamina]||flags[Glider];}
bool needsAttack(){return ready&&flags[OriginalAura];}
bool packetWanted(){return ready&&flags[RotationSync]&&flags[Rotate]&&(unsigned(options[RotateMask].load())&1)&&localId&&FeatureSession::allowed();}
bool patchRotation(uint8_t*data,size_t length){
 if(!packetWanted())return false;float angles[3]={selfRotation[0],selfRotation[1],selfRotation[2]};
 if(!MojingPacket::patch(data,length,localId,angles))return false;
 counts[RotationSync]++;state[RotationSync]=1;return true;
}
void motion(void*self){
 if(!ready||!FeatureSession::allowed()||!needsMotion())return;
 ConfigSearch::Memory m;auto p=(uintptr_t)self,avatar=local.load();
 if(!avatar||!cls(m,p,"VCHumanoidMove")||!CurrentComponents::same(m.value<uintptr_t>(p+P::componentOwner),avatar))return;
 auto info=m.value<uintptr_t>(p+P::motionInfo);if(!cls(m,info,"LFDGFECNDGA"))return;
 auto old=m.value<uint32_t>(info+P::motionState);
 if(flags[Stamina]){
  auto id=localId.load();if(staminaOwner!=id){staminaOwner=id;staminaPrevious=false;}
  auto next=MojingPolicy::stamina(old,staminaPrevious);
  if(next!=old){std::memcpy((void*)(info+P::motionState),&next,4);counts[Stamina]++;state[Stamina]=1;}
 }
 bool inFlight=flags[Glider]&&old==P::motionFly;flying=inFlight;
 if(!inFlight)return;
 auto body=m.value<uintptr_t>(avatar+P::body);if(!live(m,body,"Rigidbody"))return;
 V v=fn<V(*)(void*,void*)>(P::velocity)((void*)body,nullptr);if(!valid(v))return;
 float factor=options[GliderFactor];v.x*=factor;v.y*=factor;v.z*=factor;
 if(ascending||descending)v.y=(int(ascending.load())-int(descending.load()))*options[GliderVertical];
 fn<void(*)(void*,V,void*)>(P::setVelocity)((void*)body,v,nullptr);counts[Glider]++;state[Glider]=1;
}
bool flightInput(int direction,bool pressed){
 if(!pressed){if(direction>0)ascending=false;else descending=false;return false;}
 if(!flags[Glider]||!flying||!FeatureSession::allowed())return false;
 if(direction>0)ascending=true;else descending=true;return true;
}
void attackElement(uint32_t id,void*payload){
 if(!ready||!flags[OriginalAura]||!FeatureSession::allowed())return;
 ConfigSearch::Memory m;if(!cls(m,(uintptr_t)payload,"PKJCFJJJJEC"))return;
 std::lock_guard<std::mutex>lock(elementMutex);auto time=now();
 while(!pendingElements.empty()&&pendingElements.front().until<time)pendingElements.pop_front();
 for(auto it=pendingElements.begin();it!=pendingElements.end();++it)if(it->id==id&&it->until>=time){
  fn<void(*)(void*,int,void*)>(P::setElement)(payload,it->element,nullptr);pendingElements.erase(it);break;
 }
}
void restoreTransforms(ConfigSearch::Memory&m,std::map<uintptr_t,TransformRecord>&records,const std::set<uintptr_t>&keep,bool rotation){
 for(auto it=records.begin();it!=records.end();){
  if(keep.count(it->first)){++it;continue;}
  auto&r=it->second;
  if(live(m,it->first,"Transform")&&m.value<uintptr_t>(it->first+0x10)==r.native&&m.value<uint32_t>(r.owner+P::runtimeId)==r.id){
   if(rotation){V current=fn<V(*)(void*,void*)>(P::getEuler)((void*)it->first,nullptr);if(equal(current,r.last))fn<void(*)(void*,V,void*)>(P::setEuler)((void*)it->first,r.original,nullptr);}
   else{V current{};fn<void(*)(void*,V*,void*)>(P::getScale)((void*)it->first,&current,nullptr);if(equal(current,r.last))fn<void(*)(void*,V*,void*)>(P::setScale)((void*)it->first,&r.original,nullptr);}
  }
  it=records.erase(it);
 }
}
void transform(ConfigSearch::Memory&m,uintptr_t owner,uint32_t id,uintptr_t t,V factor,bool rotation,std::set<uintptr_t>&keep){
 if(!live(m,t,"Transform"))return;
 auto&records=rotation?rotations:scales;
 if(records.size()>=2048&&!records.count(t))return;
 auto found=records.find(t);auto native=m.value<uintptr_t>(t+0x10);
 if(found!=records.end()&&(found->second.owner!=owner||found->second.id!=id||found->second.native!=native)){records.erase(found);found=records.end();}
 if(found==records.end()){
  V original{};if(rotation)original=fn<V(*)(void*,void*)>(P::getEuler)((void*)t,nullptr);else fn<void(*)(void*,V*,void*)>(P::getScale)((void*)t,&original,nullptr);
  if(!valid(original))return;found=records.emplace(t,TransformRecord{owner,native,id,original,original}).first;
 }
 auto&r=found->second;V desired=rotation?r.original:V{r.original.x*factor.x,r.original.y*factor.y,r.original.z*factor.z};
 if(rotation){unsigned axes=unsigned(options[RotateAxes].load())&7;if(!axes)axes=2;if(axes&1)desired.x+=angle;if(axes&2)desired.y+=angle;if(axes&4)desired.z+=angle;fn<void(*)(void*,V,void*)>(P::setEuler)((void*)t,desired,nullptr);}
 else fn<void(*)(void*,V*,void*)>(P::setScale)((void*)t,&desired,nullptr);
 r.last=desired;keep.insert(t);
}
void restoreFreeze(ConfigSearch::Memory&m,const std::set<uintptr_t>&keep){
 for(auto it=frozen.begin();it!=frozen.end();){
  if(keep.count(it->first)){++it;continue;}
  auto&r=it->second;if(live(m,it->first,"Animator")&&m.value<uintptr_t>(it->first+0x10)==r.native&&m.value<uint32_t>(r.owner+P::runtimeId)==r.id){
   float current=fn<float(*)(void*,void*)>(P::getSpeed)((void*)it->first,nullptr);
   if(current==0)fn<void(*)(void*,float,void*)>(P::setSpeed)((void*)it->first,r.original,nullptr);
  }it=frozen.erase(it);
 }
}
void freeze(ConfigSearch::Memory&m,uintptr_t e,uint32_t id,std::set<uintptr_t>&keep){
 auto a=m.value<uintptr_t>(e+P::animator);if(!live(m,a,"Animator"))return;
 auto found=frozen.find(a);auto native=m.value<uintptr_t>(a+0x10);
 if(found!=frozen.end()&&(found->second.owner!=e||found->second.id!=id||found->second.native!=native)){frozen.erase(found);found=frozen.end();}
 if(found==frozen.end()){
  float original=fn<float(*)(void*,void*)>(P::getSpeed)((void*)a,nullptr);if(!std::isfinite(original)||original<0||original>100)return;
  frozen.emplace(a,FreezeRecord{e,native,id,original});
 }
 fn<void(*)(void*,float,void*)>(P::setSpeed)((void*)a,0,nullptr);keep.insert(a);counts[Freeze]++;state[Freeze]=1;
}
void ratio(ConfigSearch::Memory&m,uintptr_t avatar){
 auto reset=[&]{if(ratioOwner&&m.value<uint32_t>(ratioOwner+P::runtimeId)==ratioId&&CurrentComponents::movement(m,ratioOwner)==ratioMotion){
   float current=m.value<float>(ratioMotion+P::moveRatioField);
   if(std::isfinite(current)&&fabsf(current-ratioLast)<.001f)fn<void(*)(void*,float,bool,void*)>(P::moveRatio)((void*)ratioOwner,ratioOriginal,true,nullptr);
  }ratioOwner=ratioMotion=0;ratioId=0;};
 if(!flags[MoveSpeed]||!avatar){reset();return;}
 auto motion=CurrentComponents::movement(m,avatar);auto id=m.value<uint32_t>(avatar+P::runtimeId);if(!motion){reset();return;}
 if(ratioOwner!=avatar||ratioId!=id||ratioMotion!=motion){
  reset();ratioOriginal=m.value<float>(motion+P::moveRatioField);
  if(!std::isfinite(ratioOriginal)||ratioOriginal<0||ratioOriginal>15)return;
  ratioOwner=avatar;ratioMotion=motion;ratioId=id;
 }
 float desired=ratioOriginal*options[MoveFactor];if(desired>100)return;
 fn<void(*)(void*,float,bool,void*)>(P::moveRatio)((void*)avatar,desired,true,nullptr);ratioLast=desired;counts[MoveSpeed]++;state[MoveSpeed]=1;
}
void dither(ConfigSearch::Memory&m,uintptr_t camera){
 if(ditherCamera&&(!flags[NoBlur]||camera!=ditherCamera)){
  if(live(m,ditherCamera,"Camera")&&m.value<uintptr_t>(ditherCamera+0x10)==ditherNative&&fn<float(*)(void*,void*)>(P::getDither)((void*)ditherCamera,nullptr)==1)
   fn<void(*)(void*,float,void*)>(P::setDither)((void*)ditherCamera,ditherOriginal,nullptr);
  ditherCamera=ditherNative=0;
 }
 if(!flags[NoBlur]||!live(m,camera,"Camera"))return;
 if(!ditherCamera){ditherOriginal=fn<float(*)(void*,void*)>(P::getDither)((void*)camera,nullptr);if(!std::isfinite(ditherOriginal))return;ditherCamera=camera;ditherNative=m.value<uintptr_t>(camera+0x10);}
 fn<void(*)(void*,float,void*)>(P::setDither)((void*)camera,1,nullptr);counts[NoBlur]++;state[NoBlur]=1;
}
void time(uint64_t t){
 bool clock=flags[ClockSkip]&&clockUntil>t;
 if(flags[ClockSkip]&&clockUntil&&t>=clockUntil){flags[ClockSkip]=false;clockUntil=0;}
 bool dialog=flags[DialogSpeed]&&esp_combat_dialog_visible();
 bool active=clock||dialog;float desired=clock?20.f:options[DialogFactor].load();
 float current=fn<float(*)(void*)>(P::getTime)(nullptr);
 if(!std::isfinite(current)||current<0||current>100)return;
 if(active){if(!timeApplied){timeOriginal=current;timeApplied=true;}else if(current!=timeLast)timeOriginal=current;fn<void(*)(float,void*)>(P::setTime)(desired,nullptr);timeLast=desired;counts[clock?ClockSkip:DialogSpeed]++;state[clock?ClockSkip:DialogSpeed]=1;}
 else if(timeApplied){if(current==timeLast)fn<void(*)(float,void*)>(P::setTime)(timeOriginal,nullptr);timeApplied=false;}
}
void move(ConfigSearch::Memory&m,uintptr_t e,V from,V to){
 auto t=m.value<uintptr_t>(e+P::transform);if(!live(m,t,"Transform"))return;
 V render{};fn<void(*)(void*,V*,void*)>(P::renderPosition)((void*)t,&render,nullptr);if(!valid(render))return;
 V local{render.x+to.x-from.x,render.y+to.y-from.y,render.z+to.z-from.z};
 fn<void(*)(void*,V,V,bool,void*)>(P::moveEntity)((void*)e,local,to,true,nullptr);
}
void weather(uint64_t t){
 if(!flags[Weather]||t-weatherAt<2000)return;weatherAt=t;
 const char*paths[]={"Data/Environment/Weather/BigWorld/Weather_ClearSky","Data/Environment/Weather/BigWorld/Weather_Cloudy","Data/Environment/Weather/BigWorld/Weather_Foggy","Data/Environment/Weather/BigWorld/Weather_Storm","Data/Environment/Weather/BigWorld/Weather_Dq_Tabeisha_Rain_Heavy","Data/Environment/Weather/BigWorld/Weather_LY_Fountain_Rain","Data/Environment/Weather/BigWorld/Weather_Snowmountain_Snow_Light","Data/Environment/Weather/BigWorld/Weather_Snowmountain_EastCoast"};
 auto sky=fn<uintptr_t(*)(void*)>(P::sky)(nullptr);ConfigSearch::Memory m;if(!live(m,sky,"EnviroSky")){state[Weather]=2;return;}
 auto path=managed(paths[int(options[WeatherIndex].load())]);if(!path)return;
 bool accepted=fn<bool(*)(void*,void*,float,float,bool,void*)>(P::weather)((void*)sky,(void*)path,1,1,false,nullptr);
 counts[Weather]++;state[Weather]=accepted?1:3;
}
bool scope(unsigned mask,bool self,bool enemy){return (self&&(mask&1))||(enemy&&(mask&2))||(!self&&(mask&4));}
void avatarParts(ConfigSearch::Memory&m,uintptr_t avatar,std::set<uintptr_t>&keep){
 auto t=m.value<uintptr_t>(avatar+P::transform);auto id=m.value<uint32_t>(avatar+P::runtimeId);
 if(flags[Bones]){
  auto a=m.value<uintptr_t>(avatar+P::animator);
  if(live(m,a,"Animator")&&fn<bool(*)(void*,void*)>(P::human)((void*)a,nullptr)){
   for(unsigned i=0;i<6;i++)if(unsigned(options[BoneMask].load())&(1u<<i)){
    auto bone=fn<uintptr_t(*)(void*,int,void*)>(P::bone)((void*)a,P::bodyBones[i],nullptr);
    float factor=options[BoneFactor];transform(m,avatar,id,bone,{factor,factor,factor},false,keep);counts[Bones]++;
   }state[Bones]=1;
  }else state[Bones]=2;
 }
 if(flags[WeaponScale]&&live(m,t,"Transform")){
  auto ty=type("UnityEngine.Transform, UnityEngine.CoreModule");if(!ty)return;
  auto array=fn<uintptr_t(*)(void*,void*,bool,void*)>(P::children)((void*)t,(void*)ty,true,nullptr);auto n=m.value<uint64_t>(array+0x18);
  if(array&&n<=4096)for(uint64_t i=0;i<n;i++){
   auto p=m.value<uintptr_t>(array+0x20+i*8);if(!live(m,p,"Transform"))continue;auto label=name(m,p);
   if(label.find("weapon")==label.npos&&label.find("equip_")==label.npos)continue;
   float factor=options[WeaponFactor];transform(m,avatar,id,p,{factor,factor,factor},false,keep);counts[WeaponScale]++;state[WeaponScale]=1;
  }
 }
}
bool mineral(uint32_t config){int category=EspCategories::find(config);if(category<0||EspCategories::items[category].group!=2)return false;std::string n=EspCategories::items[category].name;for(auto k:{"矿","铁","水晶","石珀","夜泊石","紫晶","萃凝晶","万相石","虹滴晶"})if(n.find(k)!=n.npos)return true;return false;}
bool originalAura(ConfigSearch::Memory&m,uint32_t id,uintptr_t entity,V position,uint64_t t){
 if(esp_combat_status(1)<=0){state[OriginalAura]=2;return false;}
 auto parameters=AuraOptions::config(1);auto selected=AuraOptions::sample(parameters,auraGenerator);
 if(!selected.usable){state[OriginalAura]=5;return false;}
 auto manager=fn<uintptr_t(*)(void*)>(P::eventManager)(nullptr);if(!cls(m,manager,"JMLCGKFMINL")){state[OriginalAura]=2;return false;}
 auto ty=type("ADJEGKBHHFF, Assembly-CSharp");if(!ty)return false;
 for(int part=0;part<selected.parts;++part){
  if(!flags[OriginalAura]||!FeatureSession::allowed())return false;
  auto event=fn<uintptr_t(*)(void*,bool,void*)>(P::create)((void*)ty,true,nullptr);if(!cls(m,event,"ADJEGKBHHFF")){state[OriginalAura]=-2;flags[OriginalAura]=false;return false;}
  fn<void(*)(void*,uint32_t,void*)>(P::eventTarget)((void*)event,id,nullptr);
  putFloat(event+P::eventDamage,MojingPolicy::damage(selected.damage/selected.parts));putFloat(event+P::eventAux,10000000);
  fn<void(*)(void*,V,void*)>(P::eventPosition)((void*)event,position,nullptr);
  {std::lock_guard<std::mutex>lock(elementMutex);if(pendingElements.size()>=64)pendingElements.pop_front();pendingElements.push_back({id,part?selected.secondary:selected.primary,t+300});}
  fn<void(*)(void*,void*,bool,void*)>(P::eventDispatch)((void*)manager,(void*)event,false,nullptr);
  counts[OriginalAura]++;
 }
 state[OriginalAura]=1;(void)entity;return true;
}
void moveUp(){std::lock_guard<std::mutex>lock(mutex);if(jobs.size()<16)jobs.push_back({1});}
void requestMap(float x,float z){if(!std::isfinite(x)||!std::isfinite(z)||fabsf(x)>100000||fabsf(z)>100000)return;std::lock_guard<std::mutex>lock(mutex);if(jobs.size()<16)jobs.push_back({5,0,0,{x,0,z}});}
void requestClock(){std::lock_guard<std::mutex>lock(mutex);if(jobs.size()<16)jobs.push_back({2});}
bool popAim(bool gather){if(!FeatureSession::allowed())return false;aimMode=gather?2:1;return true;}
bool aimPending(){return aimMode!=0;}
void requestAim(uintptr_t entity,uint32_t id){if(!aimMode||!FeatureSession::allowed())return;std::lock_guard<std::mutex>lock(mutex);if(jobs.size()<16)jobs.push_back({3,entity,id});}
void setVolumeEnabled(bool v){volumeKeys=v;}
bool volumeEnabled(){return volumeKeys.load();}
int overlayFps(){return frameLimit.load();}
void setOverlayFps(int v){frameLimit=std::clamp(v,15,240);}
void volumeKey(int direction){if(volumeKeys&&FeatureSession::allowed())routeStep(direction,true);}
void routeLoad(const std::string& filename){
 if(!MojingPolicy::filename(filename)){std::lock_guard<std::mutex>lock(mutex);routeStatus="文件名无效";return;}
 auto path=std::string(TeleportCoordinates::directory)+"/"+filename;std::vector<TeleportCoordinates::Position> result;
 auto loaded=TeleportCoordinates::loadFile(path.c_str(),result,TeleportCoordinates::appendTagged);
 std::lock_guard<std::mutex>lock(mutex);if(loaded.error!=TeleportCoordinates::LoadError::None){routeStatus="路线读取失败，保留当前路线";return;}
 route.clear();for(auto v:result)route.push_back({v.x,v.y,v.z});selectedRoute=0;routeStatus="已读取 "+std::to_string(route.size())+" 个路线点";
}
bool routeRemove(const std::string& filename){if(!MojingPolicy::filename(filename))return false;auto p=std::string(TeleportCoordinates::directory)+"/"+filename;return unlink(p.c_str())==0;}
void routeStep(int delta,bool submit){std::lock_guard<std::mutex>lock(mutex);selectedRoute=MojingPolicy::routeStep(selectedRoute,delta,route.size());if(submit&&selectedRoute>=0&&jobs.size()<16)jobs.push_back({4,0,0,route[size_t(selectedRoute)]});}
std::vector<Point>routePoints(){std::lock_guard<std::mutex>lock(mutex);return route;}
int routeIndex(){std::lock_guard<std::mutex>lock(mutex);return selectedRoute;}
std::string routeMessage(){std::lock_guard<std::mutex>lock(mutex);return routeStatus;}
bool startSpawn(bool random,const std::vector<uint32_t>& ids,float rate,bool network,int target){
 if(!random&&ids.empty())return false;
 {std::lock_guard<std::mutex>lock(mutex);spawnIds=ids;spawnCursor=0;spawnRandom=random;spawnVariant=true;}
 SpawnRuntime::Request request;request.configId=random?MojingRandom::ids[0]:ids[0];request.syncNetwork=network;request.target=target?SpawnRuntime::Target::Teammate:SpawnRuntime::Target::Self;
 if(!SpawnRuntime::startLoop(request,rate)){spawnVariant=false;return false;}return true;
}
void adjustSpawn(SpawnRuntime::Request&request){
 if(!spawnVariant)return;std::lock_guard<std::mutex>lock(mutex);
 request.configId=spawnRandom?MojingRandom::ids[MojingPolicy::random(spawnRng)%MojingRandom::count]:spawnIds[spawnCursor++%spawnIds.size()];
}
const char*status(int i){
 if(i<0||i>=FeatureCount)return "";
 if(state[i]<0)return state[i]==-1?"版本或入口不匹配":"对象创建或挂钩失败";
 if(!flags[i])return "已关闭";
 switch(state[i].load()){case 1:return "已调用，效果待实测";case 2:return "等待有效角色或组件";case 3:return "游戏未接受本次请求";case 5:return "未选择随机元素，已暂停";default:return "等待匹配场景或目标";}
}
void tick(uintptr_t b,bool allowed){
 struct HookDemand{~HookDemand(){SafeHooks::want(SafeHooks::Floor,flags[DestroyFloor]);}} hookDemand;
 if(!allowed&&previousRun)stop();previousRun=allowed;
 if(auraHistoryClear.exchange(false)||!flags[OriginalAura]){auraHistory.clear();auraQueue.clear();auraHud.clear();AuraTarget::clear(1);}
 bool any=false;for(auto&v:flags)any|=v.load();auto draw=drawing();
 bool pending=false;{std::lock_guard<std::mutex>lock(mutex);pending=!jobs.empty();}
 if(!any&&!draw.enabled&&!draw.routeMarkers&&!pending&&scales.empty()&&rotations.empty()&&frozen.empty()&&!ratioOwner&&!ditherCamera&&!timeApplied&&!volumeKeys)return;
 module=b;ConfigSearch::Memory m;
 if(!ready){bool ok=esp_game_build_supported(b)&&CombatExtensions::prepare(b);for(auto e:P::entries)for(unsigned i=0;i<4&&ok;i++)ok=m.value<uint32_t>(b+e.rva+i*4)==e.words[i];if(!ok){for(int i=0;i<FeatureCount;i++)if(flags[i]){state[i]=-1;flags[i]=false;}return;}ready=true;}
 if(flags[DestroyFloor]&&!originalPartDamage&&SafeHooks::install(SafeHooks::Floor,(void*)(b+P::damagePart),(void*)damageFloor,(void**)&originalPartDamage)!=0){state[DestroyFloor]=-2;flags[DestroyFloor]=false;}
 if(!allowed){ratio(m,0);dither(m,0);time(now());restoreTransforms(m,scales,{},false);restoreTransforms(m,rotations,{},true);restoreFreeze(m,{});return;}
 auto avatar=fn<uintptr_t(*)(void*)>(P::player)(nullptr);if(!cls(m,avatar,"PECHLEKMHDF"))avatar=0;
 local=avatar;localId=m.value<uint32_t>(avatar+P::runtimeId);if(needsMotion()&&esp_combat_stick_install()!=1){for(auto i:{Stamina,Glider})if(flags[i])state[i]=-2;}
 if(flags[RotationSync]&&esp_silent_port_transport(b)!=1){flags[RotationSync]=false;state[RotationSync]=-2;}
 auto t=now();ratio(m,avatar);weather(t);
 auto camera=fn<uintptr_t(*)(void*)>(P::camera)(nullptr);if(!live(m,camera,"Camera"))camera=0;
 dither(m,camera);
 std::deque<Job> requests;{std::lock_guard<std::mutex>lock(mutex);requests.swap(jobs);}
 V origin{};if(avatar)origin=fn<V(*)(void*,void*)>(P::position)((void*)avatar,nullptr);
 for(auto job:requests){
  if(job.op==2){flags[ClockSkip]=true;clockUntil=t+15000;continue;}
  if(!avatar||!valid(origin))continue;
  if(job.op==1)fn<void(*)(V,void*)>(P::teleport)({origin.x,origin.y+100,origin.z},nullptr);
  else if(job.op==4)fn<void(*)(V,void*)>(P::teleport)(job.point,nullptr);
  else if(job.op==5){
   alignas(16) unsigned char hit[128]{};
   bool found=fn<bool(*)(V,V,void*,float,int64_t,void*)>(P::raycast)({job.point.x,10000,job.point.z},{0,-1,0},hit,20000,-1LL,nullptr);
   V point{};memcpy(&point,hit+P::raycastPoint,sizeof point);
   if(found&&valid(point))fn<void(*)(V,void*)>(P::teleport)({point.x,point.y+1,point.z},nullptr);
  }
  else if(job.op==3){
   auto root=m.value<uintptr_t>(b+P::globals),world=m.value<uintptr_t>(root+P::world);
   if(!cls(m,world,"LFEMMJADHPE"))continue;
   auto target=fn<uintptr_t(*)(uintptr_t,uint32_t,void*)>(P::entityById)(world,job.id,nullptr);
   if(target!=job.entity||!cls(m,target,"GHADAKGCNPJ")&&!cls(m,target,"IEICPOPOLNE"))continue;
   auto position=fn<V(*)(void*,void*)>(P::position)((void*)target,nullptr);if(!valid(position))continue;
   if(aimMode.exchange(0)==2)move(m,target,position,origin);
  }
 }
 time(t);
 const auto requestedAura=AuraOptions::config(1);
 const uint64_t scanInterval=flags[OriginalAura]?uint64_t(std::max(1.f,std::min(100.f,1000.f/requestedAura.frequency))):100;
 if(t-scanAt<scanInterval)return;
 float dt=scanAt?std::clamp(float(t-scanAt)/1000,0.f,.1f):.1f;scanAt=t;angle=fmodf(angle+options[RotateSpeed]*dt,360);
 auto root=m.value<uintptr_t>(b+P::globals),world=m.value<uintptr_t>(root+P::world);
 auto list=m.value<uintptr_t>(world+P::entities),array=m.value<uintptr_t>(list+0x10);int n=m.value<int>(list+0x18);
 if(!avatar||!valid(origin)||!cls(m,world,"LFEMMJADHPE")||!array||n<0||n>65536||uint64_t(n)>m.value<uint64_t>(array+0x18))return;
 const auto aura=AuraOptions::config(1);const auto auraInterval=uint64_t(std::max(1.f,1000.f/aura.frequency));
 auraHistory.context(world,avatar,aura.loop);auraHud.context(world,avatar);
 if(flags[OriginalAura])auraHistory.prune([&](uint32_t id,uintptr_t previous){
  auto entity=fn<uintptr_t(*)(uintptr_t,uint32_t,void*)>(P::entityById)(world,id,nullptr);
  if(entity!=previous||!cls(m,entity,"GHADAKGCNPJ"))return false;
  V at=fn<V(*)(void*,void*)>(P::position)((void*)entity,nullptr);return valid(at)&&distance(at,origin)<=aura.radius;
 });
 bool worldDue=t-worldAt>=uint64_t(options[WorldInterval].load());if(worldDue)worldAt=t;
 std::set<uintptr_t> keepScales,keepRotation,keepFrozen;
 auto applyObject=[&](uintptr_t e,bool self,bool enemy){
  auto id=m.value<uint32_t>(e+P::runtimeId);auto transformPointer=m.value<uintptr_t>(e+P::transform);
  if(flags[Scale]&&scope(unsigned(options[ScaleMask].load()),self,enemy)){transform(m,e,id,transformPointer,{options[ScaleX],options[ScaleY],options[ScaleZ]},false,keepScales);counts[Scale]++;state[Scale]=1;}
  if(flags[Rotate]&&scope(unsigned(options[RotateMask].load()),self,enemy)){transform(m,e,id,transformPointer,{},true,keepRotation);counts[Rotate]++;state[Rotate]=1;}
 };
 applyObject(avatar,true,false);avatarParts(m,avatar,keepScales);
 if(flags[Rotate]&&(unsigned(options[RotateMask].load())&1)){
  auto transform=m.value<uintptr_t>(avatar+P::transform);
  if(live(m,transform,"Transform")){V value=fn<V(*)(void*,void*)>(P::getEuler)((void*)transform,nullptr);if(valid(value)){selfRotation[0]=value.x;selfRotation[1]=value.y;selfRotation[2]=value.z;}}
 }
 Rect rect{};if(camera&&(draw.enabled||draw.routeMarkers))fn<void(*)(void*,Rect*,void*)>(P::viewRect)((void*)camera,&rect,nullptr);
 std::vector<AuraTarget::Candidate> hudCandidates;
 std::vector<Label> labels;unsigned scanned=0;std::set<uint32_t> current;
 // Restore records using the complete live identity list, while limiting expensive calls.
 unsigned rows=flags[OriginalAura]?unsigned(n):std::min(unsigned(n),4096u),start=n?scanCursor%unsigned(n):0;
 for(unsigned j=0;j<rows;j++){
  if(m.value<uintptr_t>(list+0x10)!=array)break;
  auto e=m.value<uintptr_t>(array+0x20+((start+j)%unsigned(n))*8);if(!e||e==avatar)continue;
  bool enemy=cls(m,e,"GHADAKGCNPJ"),gadget=cls(m,e,"IEICPOPOLNE"),remote=cls(m,e,"PECHLEKMHDF");if(!enemy&&!gadget&&!remote)continue;
  auto id=m.value<uint32_t>(e+P::runtimeId),config=m.value<uint32_t>(e+P::configId),kind=m.value<unsigned>(e+P::entityType);current.insert(id);scanned++;
  V position=fn<V(*)(void*,void*)>(P::position)((void*)e,nullptr);if(!valid(position))continue;
  float d=distance(position,origin);if(!std::isfinite(d))continue;
  if(d<=options[WorldRange]){
   applyObject(e,false,enemy);
   if(flags[Freeze]&&enemy)freeze(m,e,id,keepFrozen);
   if(worldDue){
    if(flags[MonsterFall]&&enemy){move(m,e,position,{position.x,-100000000.f,position.z});counts[MonsterFall]++;state[MonsterFall]=1;}
    else if(flags[Gather]){
     unsigned mask=unsigned(options[GatherMask].load());bool selected=(enemy&&(mask&1))||(gadget&&kind==26&&(mask&2))||(gadget&&(kind==21||kind==22)&&(mask&4))||(gadget&&mineral(config)&&(mask&8))||(gadget&&kind==17&&(mask&16));
     if(selected){V to{origin.x+options[OffsetX],origin.y+options[OffsetY],origin.z+options[OffsetZ]};if(distance(position,to)>=1){move(m,e,position,to);counts[Gather]++;state[Gather]=1;}}
    }
    if(flags[Seelie]&&gadget){auto object=m.value<uintptr_t>(e+P::gameObject);if(live(m,object,"GameObject")&&MojingPolicy::seelie(name(m,object))){move(m,e,position,origin);counts[Seelie]++;state[Seelie]=1;}}
   }

  }
  if(flags[OriginalAura]&&enemy&&d<=aura.radius)hudCandidates.push_back({e,id,config,d});
  if(flags[OriginalAura]&&enemy&&d<=aura.radius&&AuraOptions::capacity(auraQueue.size(),aura.limit)&&auraHistory.due(id,e,t,auraInterval)&&std::none_of(auraQueue.begin(),auraQueue.end(),[&](auto v){return v.second==id;}))auraQueue.emplace_back(e,id);
  if(draw.enabled&&camera&&d<=draw.range&&labels.size()<2048&&(draw.all||EspCategories::allows(config))){
   V relative=fn<V(*)(V,void*)>(P::worldPosition)(position,nullptr),screen{};if(!valid(relative))continue;
   fn<void(*)(void*,V*,int,V*)>(P::project)((void*)camera,&relative,0,&screen);
   screen.x=rect.x+screen.x*rect.w;screen.y=rect.y+screen.y*rect.h;
   if(!std::isfinite(screen.x)||!std::isfinite(screen.y)||!std::isfinite(screen.z))continue;
   const char*category=EspCategories::name(config);std::string label=category?category:enemy?"怪物":remote?"角色":"物件";
   if(draw.debug){auto object=m.value<uintptr_t>(e+P::gameObject);if(live(m,object,"GameObject"))label=name(m,object);}
   labels.push_back({id,config,enemy?2u:remote?1u:4u,screen,position,d,label});
  }
 }
 scanCursor=n?(start+rows)%unsigned(n):0;
 // A bounded sweep retains earlier records until their identity is absent.
 if(unsigned(n)>rows){
  for(auto&v:scales)if(v.second.owner!=avatar&&!current.count(v.second.id)&&m.value<uint32_t>(v.second.owner+P::runtimeId)==v.second.id&&flags[Scale])keepScales.insert(v.first);
  for(auto&v:rotations)if(v.second.owner!=avatar&&!current.count(v.second.id)&&m.value<uint32_t>(v.second.owner+P::runtimeId)==v.second.id&&flags[Rotate])keepRotation.insert(v.first);
  for(auto&v:frozen)if(!current.count(v.second.id)&&m.value<uint32_t>(v.second.owner+P::runtimeId)==v.second.id&&flags[Freeze])keepFrozen.insert(v.first);
 }
 restoreTransforms(m,scales,keepScales,false);restoreTransforms(m,rotations,keepRotation,true);restoreFreeze(m,keepFrozen);
 if(!flags[OriginalAura]){auraQueue.clear();auraHistory.clear();}
 else if(aura.randomElement&&!aura.mask){auraQueue.clear();auraHud.clear();state[OriginalAura]=5;}
 else if(t-auraAt>=auraInterval&&!auraQueue.empty()){
  auraAt=t;bool hudBatch=false;
  for(int submitted=0;AuraOptions::capacity(submitted,aura.limit)&&!auraQueue.empty()&&flags[OriginalAura];++submitted){
   auto candidate=auraQueue.front();auraQueue.pop_front();auto e=fn<uintptr_t(*)(uintptr_t,uint32_t,void*)>(P::entityById)(world,candidate.second,nullptr);
   if(e==candidate.first&&cls(m,e,"GHADAKGCNPJ")&&auraHistory.due(candidate.second,e,t,auraInterval)){
    V at=fn<V(*)(void*,void*)>(P::position)((void*)e,nullptr);
    if(valid(at)&&distance(at,origin)<=aura.radius){
     if(originalAura(m,candidate.second,e,at,t)){
      auraHistory.submitted(candidate.second,e,t);
      if(!hudBatch){auraHud.beginBatch();hudBatch=true;}
      auraHud.submitted({e,candidate.second,m.value<uint32_t>(e+P::configId),distance(at,origin)});
     }else auraHud.remove(e,candidate.second);
    }
   }
  }
 }
 auto auraView=auraHud.refresh(hudCandidates,[&](const AuraTarget::Candidate& c,const AuraTarget::View* identity){
  auto view=AuraTarget::read(m,b,c.entity,c.runtime,c.config,c.distance,P::objectName,P::gameObject,identity);
  if(view.fallback.empty())if(const char* label=EspCategories::name(c.config))view.fallback=label;
  return view;
 });
 AuraTarget::publish(1,std::move(auraView));
 if(spawnVariant&&!SpawnRuntime::snapshot().loopActive)spawnVariant=false;
 if(draw.routeMarkers&&camera){
  auto points=routePoints();auto selected=routeIndex();
  for(int i=std::max(0,selected-1);i<=std::min(int(points.size())-1,selected+1);i++){
   auto p=points[size_t(i)];V relative=fn<V(*)(V,void*)>(P::worldPosition)(p,nullptr),screen{};
   fn<void(*)(void*,V*,int,V*)>(P::project)((void*)camera,&relative,0,&screen);
   screen.x=rect.x+screen.x*rect.w;screen.y=rect.y+screen.y*rect.h;
   if(std::isfinite(screen.x)&&std::isfinite(screen.y)&&std::isfinite(screen.z))
    labels.push_back({unsigned(i+1),0,8,screen,p,distance(p,origin),i==selected?"当前点":i<selected?"前一项":"后一项"});
  }
 }
 {std::lock_guard<std::mutex>lock(mutex);shown.swap(labels);seenEntities=scanned;publishedAt=t;}
}
}
