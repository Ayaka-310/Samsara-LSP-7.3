#include "Version73.hpp"
#include "Version73Profile.hpp"
#ifndef ZAKO_VERSION73_TEST
#include "features/config_search.h"
#include "features/safe_hooks.h"
#include <android/log.h>
#include <elf.h>
#endif
#include <atomic>
#include <chrono>
#include <deque>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <fstream>
#include <random>
#include "features/PositionEditor.hpp"
#include "features/aura_options.h"
#include "features/aura_target.h"
#include <sys/uio.h>
#include <unistd.h>
#include <sys/types.h>
#include <cmath>
#include <vector>
#include <algorithm>
#include <string>
#include <cctype>

namespace Version73 {
namespace {
using namespace EntityDrawing;
using namespace GameFeatures;
using M=ConfigSearch::Memory;
uintptr_t base=0;
bool checked=false,ready=false;
std::array<bool,Profile::MethodCount> valid{};
std::mutex partyMutex;
Snapshot lastTeam;
struct Request {uint64_t guid=0,world=0;uint32_t config=0;int slot=-1;double at=0;};
Request pending;
double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
template<class F>F fn(Profile::Method method){
#ifdef ZAKO_VERSION73_TEST
    return reinterpret_cast<F>(Version73Test::resolve(method));
#else
    return reinterpret_cast<F>(base+Profile::entries[method].rva);
#endif
}
uintptr_t pointer(M& m,uintptr_t at){return M::address(m.value<uintptr_t>(at));}
std::string name(M& m,uintptr_t object){
    char text[128]{};
    auto klass=pointer(m,object);
    if(!m.read(pointer(m,klass+Profile::className),text,sizeof(text)-1))return {};
    return text;
}
bool live(M& m,uintptr_t object){return object&&pointer(m,object+0x10)!=0;}
bool has(std::initializer_list<Profile::Method> methods){for(auto method:methods)if(!valid[method])return false;return true;}
uintptr_t globals(M& m){return pointer(m,base+Profile::globals);}
uintptr_t world(M& m){return pointer(m,globals(m)+Profile::world);}
uint32_t pin(uintptr_t object){return object?fn<uint32_t(*)(uintptr_t,int,void*)>(Profile::Pin)(object,3,nullptr):0;}
void unpin(uint32_t& root){if(root)fn<void(*)(uint32_t,void*)>(Profile::Unpin)(root,nullptr);root=0;}
uintptr_t text(const std::string& value){return fn<uintptr_t(*)(void*,const char*,void*)>(Profile::CreateString)(nullptr,value.c_str(),nullptr);}
std::string stringValue(M& m,uintptr_t object){
    int count=m.value<int>(object+0x10);if(!object||count<0||count>512)return {};
    std::u16string in(count,0);if(count&&!m.read(object+0x14,in.data(),count*2))return {};
    std::string out;
    for(int i=0;i<count;i++){
        uint32_t c=in[i];
        if(c>=0xd800&&c<=0xdbff){if(++i>=count||in[i]<0xdc00||in[i]>0xdfff)return {};c=0x10000+((c-0xd800)<<10)+(in[i]-0xdc00);}
        else if(c>=0xdc00&&c<=0xdfff)return {};
        if(c<32)continue;
        if(c<128)out+=char(c);
        else if(c<2048){out+=char(0xc0|(c>>6));out+=char(0x80|(c&63));}
        else if(c<65536){out+=char(0xe0|(c>>12));out+=char(0x80|((c>>6)&63));out+=char(0x80|(c&63));}
        else{out+=char(0xf0|(c>>18));out+=char(0x80|((c>>12)&63));out+=char(0x80|((c>>6)&63));out+=char(0x80|(c&63));}
    }
    return out;
}
uintptr_t transform(M& m,uintptr_t entity){
    auto object=pointer(m,entity+Profile::EntityTransform);
    return live(m,object)&&name(m,object)=="Transform"?object:0;
}
bool position(M& m,uintptr_t entity,Point& result){
    auto object=transform(m,entity);if(!object)return false;
    result=fn<Point(*)(uintptr_t,void*)>(Profile::TransformPosition)(object,nullptr);
    return finite(result);
}
std::string sceneName(M& m,uintptr_t entity){
    auto t=transform(m,entity);if(!t)return {};
    auto object=fn<uintptr_t(*)(uintptr_t,void*)>(Profile::ComponentObject)(t,nullptr);
    if(!live(m,object))return {};
    return stringValue(m,fn<uintptr_t(*)(uintptr_t,void*)>(Profile::ObjectName)(object,nullptr));
}
uintptr_t player(M& m){
    auto object=fn<uintptr_t(*)(void*)>(Profile::Player)(nullptr);
    return name(m,object)=="ABNINHDJNFG"&&m.value<uint32_t>(object+Profile::EntityRuntime)?object:0;
}
void team(M& m,uintptr_t manager,uintptr_t actor,Snapshot& output){
    if(!has({Profile::TeamList,Profile::Role,Profile::AvatarById}))return;
    auto root=globals(m),teams=pointer(m,root+Profile::teamManager),items=pointer(m,root+Profile::itemManager);
    if(name(m,teams)!="OBFOLMCNOPH"||name(m,items)!="DDGDLBNCBEO")return;
    auto list=fn<uintptr_t(*)(uintptr_t,void*)>(Profile::TeamList)(teams,nullptr);
    auto array=pointer(m,list+0x10);int count=m.value<int>(list+0x18);
    if(!array||count<1||count>8||uint64_t(count)>m.value<uint64_t>(array+0x18))return;
    for(int i=0;i<std::min(count,4);i++){
        auto guid=m.value<uint64_t>(array+0x20+i*8);if(!guid)continue;
        auto role=fn<uintptr_t(*)(uintptr_t,uint64_t,void*)>(Profile::Role)(items,guid,nullptr);
        if(name(m,role)!="JEEJEJFBFMK")continue;
        auto runtime=m.value<uint32_t>(role+Profile::RoleRuntime);
        auto member=runtime?fn<uintptr_t(*)(uintptr_t,uint32_t,void*)>(Profile::AvatarById)(manager,runtime,nullptr):0;
        if(name(m,member)!="ABNINHDJNFG"||m.value<uint64_t>(member+Profile::EntityGuid)!=guid)continue;
        output.team[i]={m.value<uint32_t>(member+Profile::EntityConfig),runtime,{},member==actor,guid};
    }
    output.teamReady=true;
}
void switchTick(M& m,uintptr_t manager,uintptr_t actor){
    Request request;
    {std::lock_guard<std::mutex> lock(partyMutex);request=pending;}
    if(request.slot<0)return;
    auto clear=[&]{std::lock_guard<std::mutex> lock(partyMutex);if(pending.guid==request.guid&&pending.at==request.at)pending={};};
    if(manager!=request.world||now()-request.at>1){clear();return;}
    auto controller=pointer(m,globals(m)+Profile::controller);
    if(name(m,controller)!="EHHKFENGJFD")return;
    if(m.value<uint64_t>(actor+Profile::EntityGuid)==request.guid){clear();return;}
    if(!has({Profile::Switch})){clear();return;}
    bool accepted=fn<bool(*)(uintptr_t,uint64_t,uint32_t,bool,bool,bool,bool,bool,bool,void*)>(Profile::Switch)
        (controller,request.guid,0,false,false,false,false,false,false,nullptr);
    __android_log_print(ANDROID_LOG_INFO,"Zako73","party request accepted=%d reason=%d",accepted,m.value<int>(controller+Profile::SwitchReason));
    clear();
}
float option(const Config& c,size_t i,float fallback=0){return i<c.values.size()&&std::isfinite(c.values[i])?c.values[i]:fallback;}
std::atomic<bool> flying{false},up{false},down{false};
std::atomic<float> stickX{0},stickY{0};
std::atomic<double> stickAt{0};
bool flightHooks=false;
uintptr_t body=0,bodyNative=0,flightOwner=0;
uint32_t bodyRoot=0;
bool gravity=true;
Point flightPosition{};
double flightAt=0;
void(*stickOriginal)(uintptr_t,void*)=nullptr;
bool(*jumpOriginal)(uintptr_t,void*,void*)=nullptr;
bool(*sprintOriginal)(uintptr_t,void*,void*)=nullptr;
void(*jumpUpOriginal)(uintptr_t,void*,void*)=nullptr;
void(*sprintUpOriginal)(uintptr_t,void*,void*)=nullptr;
void stick(uintptr_t self,void* method){
    stickOriginal(self,method);if(!flying)return;
    M m;
    if(!m.value<uint8_t>(self+0x40)){stickX=stickY=0;stickAt=now();return;}
    bool fixed=m.value<uint8_t>(self+0x58);
    float dx=m.value<float>(self+0x48)-m.value<float>(self+(fixed?0x70:0x68));
    float dy=m.value<float>(self+0x4c)-m.value<float>(self+(fixed?0x74:0x6c));
    float scale=m.value<float>(self+0xac),ratio=m.value<float>(self+0x2c);
    int width=m.value<int>(self+0xa4);
    if(!std::isfinite(scale)||scale<=0||!std::isfinite(ratio)||ratio<=0||width<=0||!std::isfinite(dx)||!std::isfinite(dy))return;
    float length=std::hypot(dx,dy),radius=ratio*width/scale;
    if(!std::isfinite(radius)||radius<1||length>10000)return;
    float factor=length<2?0:1/std::max(radius,length);
    stickX=dx*factor;stickY=dy*factor;stickAt=now();
}
bool jump(uintptr_t self,void* event,void* method){if(flying){up=true;return true;}return jumpOriginal(self,event,method);}
bool sprint(uintptr_t self,void* event,void* method){if(flying){down=true;return true;}return sprintOriginal(self,event,method);}
void jumpUp(uintptr_t self,void* event,void* method){up=false;jumpUpOriginal(self,event,method);}
void sprintUp(uintptr_t self,void* event,void* method){down=false;sprintUpOriginal(self,event,method);}
bool hook(Profile::Method method,void* replacement,void** original,SafeHooks::Group group){
    return valid[method]&&SafeHooks::install(group,reinterpret_cast<void*>(base+Profile::entries[method].rva),replacement,original)==0;
}
void endFlight(M& m){
    flying=false;
    if(live(m,body)&&pointer(m,body+0x10)==bodyNative)fn<void(*)(uintptr_t,bool,void*)>(Profile::GravitySet)(body,gravity,nullptr);
    unpin(bodyRoot);body=bodyNative=flightOwner=0;up=down=false;stickX=stickY=0;
    SafeHooks::want(SafeHooks::Flight73,false);
}
State flight(M& m,const Config& c,uintptr_t actor){
    State result;
    result.available=has({Profile::GravityGet,Profile::GravitySet,Profile::VelocitySet,Profile::SetAvatarPosition,Profile::AvatarPosition,
        Profile::Stick,Profile::JumpDown,Profile::JumpUp,Profile::SprintDown,Profile::SprintUp,Profile::ComponentTransform,Profile::TransformForward,Profile::Pin,Profile::Unpin});
    if(!result.available){result.message="7.3 flight API mismatch";return result;}
    if(!c.enabled){endFlight(m);result.message="Disabled";return result;}
    if(!flightHooks){
        bool ok=hook(Profile::Stick,(void*)stick,(void**)&stickOriginal,SafeHooks::Flight73)&&
            hook(Profile::JumpDown,(void*)jump,(void**)&jumpOriginal,SafeHooks::Flight73)&&
            hook(Profile::JumpUp,(void*)jumpUp,(void**)&jumpUpOriginal,SafeHooks::Flight73)&&
            hook(Profile::SprintDown,(void*)sprint,(void**)&sprintOriginal,SafeHooks::Flight73)&&
            hook(Profile::SprintUp,(void*)sprintUp,(void**)&sprintUpOriginal,SafeHooks::Flight73);
        if(!ok){SafeHooks::want(SafeHooks::Flight73,false);result.available=false;result.message="7.3 flight hook unavailable";return result;}
        flightHooks=true;
    }
    SafeHooks::want(SafeHooks::Flight73,true);
    if(!actor){if(body)endFlight(m);result.message="Waiting for player";return result;}
    auto next=pointer(m,actor+Profile::EntityBody);
    if(!live(m,next)||name(m,next)!="Rigidbody"){if(body)endFlight(m);result.message="Waiting for Rigidbody";return result;}
    Point absolute=fn<Point(*)(void*)>(Profile::AvatarPosition)(nullptr);
    if(!finite(absolute)){result.message="Invalid player position";return result;}
    if(body!=next||flightOwner!=actor||bodyNative!=pointer(m,next+0x10)){
        endFlight(m);body=next;bodyNative=pointer(m,next+0x10);flightOwner=actor;bodyRoot=pin(body);
        gravity=fn<bool(*)(uintptr_t,void*)>(Profile::GravityGet)(body,nullptr);flightPosition=absolute;flightAt=now();
    }
    double current=now();float dt=std::clamp(float(current-flightAt),0.f,.05f);flightAt=current;
    float distance=std::hypot(std::hypot(absolute.x-flightPosition.x,absolute.y-flightPosition.y),absolute.z-flightPosition.z);
    if(distance>5)flightPosition=absolute;
    float sx=current-stickAt<.25?stickX.load():0,sy=current-stickAt<.25?stickY.load():0;
    auto camera=fn<uintptr_t(*)(void*)>(Profile::MainCamera)(nullptr);
    if(live(m,camera)&&(std::abs(sx)+std::abs(sy)>.001f)){
        auto t=fn<uintptr_t(*)(uintptr_t,void*)>(Profile::ComponentTransform)(camera,nullptr);
        if(live(m,t)){
            Point forward=fn<Point(*)(uintptr_t,void*)>(Profile::TransformForward)(t,nullptr);
            float length=std::hypot(forward.x,forward.z),step=std::clamp(option(c,0,50),.1f,100.f)*dt;
            if(finite(forward)&&length>.001f){flightPosition.x+=(forward.x*sy+forward.z*sx)/length*step;flightPosition.z+=(forward.z*sy-forward.x*sx)/length*step;}
        }
    }
    flightPosition.y+=(int(up.load())-int(down.load()))*std::clamp(option(c,1,50),.1f,100.f)*dt;
    flying=true;
    SafeHooks::want(SafeHooks::Flight73,true);
    fn<void(*)(uintptr_t,bool,void*)>(Profile::GravitySet)(body,false,nullptr);
    Point zero{};fn<void(*)(uintptr_t,Point*,void*)>(Profile::VelocitySet)(body,&zero,nullptr);
    fn<void(*)(Point,void*)>(Profile::SetAvatarPosition)(flightPosition,nullptr);
    static uint64_t calls=0;result.calls=++calls;result.active=true;result.message="7.3 flight update applied";
    return result;
}
struct TextTarget {
    uintptr_t object=0,native=0,original=0,last=0;
    uint32_t root=0,originalRoot=0,lastRoot=0;
    std::string value;
    uint64_t calls=0;
};
TextTarget uidCorner,uidProfile;
std::unordered_map<std::string,std::pair<uintptr_t,uint32_t>> types;
uintptr_t type(M& m,const std::string& value){
    auto found=types.find(value);if(found!=types.end())return found->second.first;
    auto managedName=text(value);auto root=pin(managedName);
    auto object=fn<uintptr_t(*)(uintptr_t,bool,bool,void*)>(Profile::ReflectionType)(managedName,false,false,nullptr);
    unpin(root);
    auto klass=name(m,object);
    if(klass!="RuntimeType"&&klass!="MonoType")return 0;
    auto handle=pin(object);if(!handle)return 0;
    types.emplace(value,std::make_pair(object,handle));return object;
}
bool sameString(M& m,uintptr_t a,uintptr_t b){
    if(a==b)return true;if(!a||!b)return false;
    int count=m.value<int>(a+0x10);
    if(count<0||count>4096||count!=m.value<int>(b+0x10))return false;
    std::vector<char16_t> left(count),right(count);
    return m.read(a+0x14,left.data(),count*2)&&m.read(b+0x14,right.data(),count*2)&&left==right;
}
void releaseText(M& m,TextTarget& target){
    if(live(m,target.object)&&pointer(m,target.object+0x10)==target.native){
        auto current=fn<uintptr_t(*)(uintptr_t,void*)>(Profile::TextGet)(target.object,nullptr);
        if(sameString(m,current,target.last))fn<void(*)(uintptr_t,uintptr_t,void*)>(Profile::TextSet)(target.object,target.original,nullptr);
    }
    unpin(target.root);unpin(target.originalRoot);unpin(target.lastRoot);
    target.object=target.native=target.original=target.last=0;target.value.clear();
}
bool updateText(M& m,TextTarget& target,bool enabled,const std::string& value,bool profile){
    if(target.object&&(!live(m,target.object)||pointer(m,target.object+0x10)!=target.native)){
        unpin(target.root);unpin(target.originalRoot);unpin(target.lastRoot);
        target.object=target.native=target.original=target.last=0;
    }
    if(!enabled){if(target.object)releaseText(m,target);return false;}
    if(!target.object){
        if(profile){
            for(auto fullName:{"MoleMole.MonoInLevelPlayerProfilePageV3, Assembly-CSharp","MoleMole.MonoInLevelPlayerProfilePage, Assembly-CSharp"}){
                auto klass=type(m,fullName);if(!klass)continue;
                auto page=fn<uintptr_t(*)(uintptr_t,void*)>(Profile::FindObject)(klass,nullptr);
                if(live(m,page)){target.object=pointer(m,page+Profile::ProfileUid);if(live(m,target.object))break;target.object=0;}
            }
        }else{
            auto path=text("/BetaWatermarkCanvas(Clone)/Panel/TxtUID");auto pathRoot=pin(path);
            auto object=fn<uintptr_t(*)(uintptr_t,void*)>(Profile::Find)(path,nullptr);unpin(pathRoot);
            if(live(m,object)){
                auto component=text("Text");auto componentRoot=pin(component);
                target.object=fn<uintptr_t(*)(uintptr_t,uintptr_t,void*)>(Profile::Component)(object,component,nullptr);unpin(componentRoot);
            }
        }
        if(!live(m,target.object)||name(m,target.object)!="Text"){target.object=0;return false;}
        target.root=pin(target.object);target.native=pointer(m,target.object+0x10);
        target.original=fn<uintptr_t(*)(uintptr_t,void*)>(Profile::TextGet)(target.object,nullptr);target.originalRoot=pin(target.original);
    }
    auto current=fn<uintptr_t(*)(uintptr_t,void*)>(Profile::TextGet)(target.object,nullptr);
    if(target.last&&!sameString(m,current,target.last)){
        unpin(target.originalRoot);target.original=current;target.originalRoot=pin(current);
    }
    if(!target.last||target.value!=value){
        unpin(target.lastRoot);target.last=text(value);target.lastRoot=pin(target.last);target.value=value;
    }
    if(!sameString(m,current,target.last)){fn<void(*)(uintptr_t,uintptr_t,void*)>(Profile::TextSet)(target.object,target.last,nullptr);++target.calls;}
    return true;
}
uintptr_t cameraOwner=0,cameraNative=0;
uint32_t cameraRoot=0;
float originalFov=0,appliedFov=0;
State fov(M& m,const Config& config){
    State result;result.available=has({Profile::FovGet,Profile::FovSet});
    if(!result.available){result.message="7.3 FOV API mismatch";return result;}
    auto current=config.enabled?fn<uintptr_t(*)(void*)>(Profile::MainCamera)(nullptr):0;
    if(!live(m,current))current=0;
    if(current!=cameraOwner){
        if(live(m,cameraOwner)&&pointer(m,cameraOwner+0x10)==cameraNative){
            auto actual=fn<float(*)(uintptr_t,void*)>(Profile::FovGet)(cameraOwner,nullptr);
            if(std::abs(actual-appliedFov)<.05f)fn<void(*)(uintptr_t,float,void*)>(Profile::FovSet)(cameraOwner,originalFov,nullptr);
        }
        unpin(cameraRoot);cameraOwner=current;cameraNative=current?pointer(m,current+0x10):0;
        if(current){cameraRoot=pin(current);originalFov=fn<float(*)(uintptr_t,void*)>(Profile::FovGet)(current,nullptr);}
    }
    if(current){
        auto value=fn<float(*)(uintptr_t,void*)>(Profile::FovGet)(current,nullptr);
        if(std::isfinite(value)&&value>1&&std::abs(value-appliedFov)>.05f)originalFov=value;
        appliedFov=std::clamp(option(config,0,75),30.f,120.f);
        if(std::abs(value-appliedFov)>.05f)fn<void(*)(uintptr_t,float,void*)>(Profile::FovSet)(current,appliedFov,nullptr);
        result.active=true;result.message="7.3 main camera FOV applied";
    }else result.message=config.enabled?"Waiting for camera":"Disabled";
    return result;
}
struct FogFlag {Profile::Method get,set;void* original=nullptr;bool installed=false;std::atomic<bool> held{false},saved{false};};
FogFlag fogFlags[]={{Profile::FogGet,Profile::FogSet},{Profile::HeightFogGet,Profile::HeightFogSet},{Profile::VolumeFogGet,Profile::VolumeFogSet}};
template<int I>void fogSetter(bool value,void* method){
    auto& flag=fogFlags[I];if(flag.held){flag.saved=value;value=false;}
    reinterpret_cast<void(*)(bool,void*)>(flag.original)(value,method);
}
bool fog(M& m,bool enabled){
    (void)m;
    for(auto& flag:fogFlags)if(!has({flag.get,flag.set}))return false;
    for(int i=0;i<3;i++){
        auto& flag=fogFlags[i];
        if(enabled&&!flag.installed){
            void* replacement=i==0?(void*)fogSetter<0>:i==1?(void*)fogSetter<1>:(void*)fogSetter<2>;
            if(!hook(flag.set,replacement,&flag.original,SafeHooks::Fog73))return false;
            flag.installed=true;
        }
        if(enabled&&!flag.held){
            flag.saved=fn<bool(*)(void*)>(flag.get)(nullptr);flag.held=true;
            reinterpret_cast<void(*)(bool,void*)>(flag.original)(false,nullptr);
        }else if(!enabled&&flag.held.exchange(false)){
            if(!fn<bool(*)(void*)>(flag.get)(nullptr))reinterpret_cast<void(*)(bool,void*)>(flag.original)(flag.saved.load(),nullptr);
        }
    }
    SafeHooks::want(SafeHooks::Fog73,enabled);return true;
}
struct Hidden {uintptr_t native;uint32_t root;bool renderer,particle,saved;};
std::unordered_map<uintptr_t,Hidden> hidden;
std::deque<std::pair<uintptr_t,uintptr_t>> hiddenQueue;
uintptr_t scanArray=0;uint32_t scanRoot=0;uint64_t scanCursor=0,scanCount=0;
unsigned scanStage=0;double nextScan=0;
uint64_t hiddenCalls=0;
void suppress(M& m,uintptr_t object,bool renderer,bool particle){
    if(!live(m,object))return;
    auto native=pointer(m,object+0x10);auto found=hidden.find(object);
    if(found!=hidden.end()&&found->second.native!=native){unpin(found->second.root);hidden.erase(found);found=hidden.end();}
    bool current=particle?fn<bool(*)(uintptr_t,void*)>(Profile::ParticlePlaying)(object,nullptr):
        fn<bool(*)(uintptr_t,void*)>(renderer?Profile::RendererGet:Profile::BehaviourGet)(object,nullptr);
    if(found==hidden.end()){
        auto root=pin(object);if(!root)return;
        hidden.emplace(object,Hidden{native,root,renderer,particle,current});
        hiddenQueue.emplace_back(object,native);
    }else if(current)found->second.saved=true;
    if(current){
        if(particle)fn<void(*)(uintptr_t,bool,int,void*)>(Profile::ParticleStop)(object,false,0,nullptr);
        else fn<void(*)(uintptr_t,bool,void*)>(renderer?Profile::RendererSet:Profile::BehaviourSet)(object,false,nullptr);
        ++hiddenCalls;
    }
}
bool scanEffects(M& m,bool clouds,bool particles){
    if(!has({Profile::ReflectionType,Profile::FindObjects,Profile::BehaviourGet,Profile::BehaviourSet,
        Profile::RendererGet,Profile::RendererSet,Profile::ParticlePlaying,Profile::ParticleStop,Profile::ParticlePlay}))return false;
    size_t budget=std::min(size_t(32),hiddenQueue.size());
    while(budget--){
        auto item=hiddenQueue.front();hiddenQueue.pop_front();
        auto it=hidden.find(item.first);
        if(it==hidden.end()||it->second.native!=item.second)continue;
        bool alive=live(m,it->first)&&pointer(m,it->first+0x10)==it->second.native;
        bool wanted=it->second.particle?particles:clouds;
        if(alive&&wanted){hiddenQueue.push_back(item);continue;}
        auto saved=it->second;auto object=it->first;hidden.erase(it);
        if(alive&&saved.saved){
            if(saved.particle)fn<void(*)(uintptr_t,bool,void*)>(Profile::ParticlePlay)(object,false,nullptr);
            else fn<void(*)(uintptr_t,bool,void*)>(saved.renderer?Profile::RendererSet:Profile::BehaviourSet)(object,true,nullptr);
        }
        unpin(saved.root);
    }
    if(!clouds&&!particles){unpin(scanRoot);scanArray=0;return true;}
    const char* classes[]={"UnityEngine.CloudRenderer, UnityEngine.CoreModule","Cloud_Switcher, Assembly-CSharp",
        "Cloud_Switcher_ByHeight, Assembly-CSharp","UnityEngine.VolumetricFogVolume, UnityEngine.CoreModule",
        "UnityEngine.ParticleSystem, UnityEngine.ParticleSystemModule"};
    if(!scanArray&&now()>=nextScan){
        nextScan=now()+.75;
        unsigned stage=scanStage++%5;
        if((stage<4&&!clouds)||(stage==4&&!particles))return true;
        auto klass=type(m,classes[stage]);if(!klass)return false;
        scanArray=fn<uintptr_t(*)(uintptr_t,void*)>(Profile::FindObjects)(klass,nullptr);scanRoot=pin(scanArray);
        scanCount=m.value<uint64_t>(scanArray+0x18);scanCursor=0;
        if(!scanRoot||scanCount>100000){unpin(scanRoot);scanArray=0;return false;}
    }
    unsigned scanBudget=16;
    while(scanArray&&scanCursor<scanCount&&scanBudget--){
        auto object=pointer(m,scanArray+0x20+scanCursor++*8);auto kind=name(m,object);
        if(clouds&&(kind=="CloudRenderer"||kind=="VolumetricFogVolume"))suppress(m,object,false,false);
        else if(clouds&&(kind=="Cloud_Switcher"||kind=="Cloud_Switcher_ByHeight")){
            size_t offset=kind=="Cloud_Switcher"?Profile::CloudMesh:Profile::HeightCloudMesh;
            auto mesh=pointer(m,object+offset),cloud=pointer(m,object+offset+8);
            if(name(m,mesh)=="MeshRenderer")suppress(m,mesh,true,false);
            if(name(m,cloud)=="CloudRenderer")suppress(m,cloud,false,false);
        }else if(particles&&kind=="ParticleSystem")suppress(m,object,false,true);
    }
    if(scanArray&&scanCursor>=scanCount){unpin(scanRoot);scanArray=0;}
    return true;
}
uintptr_t paimonOwner=0;
bool paimonOwned=false;
State paimon(M& m,bool enabled){
    State result;result.available=has({Profile::Actor,Profile::Paimon,Profile::PaimonShow,Profile::PaimonHide});
    if(!result.available){result.message="7.3 Paimon API mismatch";return result;}
    if(!enabled&&!paimonOwned){result.message="Disabled";return result;}
    auto manager=pointer(m,globals(m)+Profile::actorManager);
    if(name(m,manager)!="ActorManager"){result.message="Waiting for ActorManager";return result;}
    auto actor=fn<uintptr_t(*)(uintptr_t,void*)>(Profile::Actor)(manager,nullptr);auto kind=name(m,actor);
    if(kind!="BaseActor"&&kind!="GlobalActor"){result.message="Waiting for global actor";return result;}
    auto object=fn<uintptr_t(*)(void*)>(Profile::Paimon)(nullptr);
    if(!object){result.message="Waiting for Paimon entity";return result;}
    if(object!=paimonOwner){paimonOwner=object;paimonOwned=false;}
    if(enabled&&!paimonOwned){fn<void(*)(uintptr_t,void*,bool,void*)>(Profile::PaimonShow)(actor,nullptr,true,nullptr);paimonOwned=true;}
    if(!enabled&&paimonOwned){fn<void(*)(uintptr_t,void*,bool,void*)>(Profile::PaimonHide)(actor,nullptr,true,nullptr);paimonOwned=false;}
    result.active=enabled;result.message=enabled?"7.3 Paimon appearance requested":"Disabled";return result;
}
#include "Version73Gameplay.hpp"
}
#include "Version73Glow.hpp"
#include "Version73Cape.hpp"

bool supported(uintptr_t module){
    static std::atomic<uintptr_t> accepted{0};
    if(module&&accepted.load()==module)return true;
    M m;Elf64_Ehdr h{};
    if(!m.read(module,&h,sizeof h)||memcmp(h.e_ident,ELFMAG,4)||h.e_machine!=EM_AARCH64||h.e_phnum>128||h.e_phentsize!=sizeof(Elf64_Phdr))return false;
    constexpr unsigned char id[]={0x47,0x47,0xe8,0xf0,0xe2,0xca,0xf1,0x13,0x4b,0xc7,0x7e,0x43,0x5e,0x18,0xa0,0x58,0x0c,0xa0,0x9b,0x51};
    for(unsigned i=0;i<h.e_phnum;i++){
        Elf64_Phdr ph{};if(!m.read(module+h.e_phoff+i*sizeof ph,&ph,sizeof ph))return false;
        if(ph.p_type!=PT_NOTE||ph.p_memsz>65536)continue;
        for(size_t at=0;at+12<=ph.p_memsz;){
            uint32_t n[3]{};if(!m.read(module+ph.p_vaddr+at,n,sizeof n))break;
            size_t names=(size_t(n[0])+3)&~size_t(3),size=(size_t(n[1])+3)&~size_t(3);
            if(names+size+12>ph.p_memsz-at)break;
            unsigned char actual[20]{};char owner[4]{};
            if(n[2]==NT_GNU_BUILD_ID&&n[0]==4&&n[1]==20&&m.read(module+ph.p_vaddr+at+12,owner,4)&&!memcmp(owner,"GNU",4)&&
               m.read(module+ph.p_vaddr+at+12+names,actual,sizeof actual)){
                bool match=!memcmp(id,actual,sizeof id);if(match)accepted=module;return match;
            }
            at+=12+names+size;
        }
    }
    return false;
}
bool prepare(uintptr_t module){
    if(checked)return base==module&&ready;
    if(!supported(module))return false;
    base=module;checked=true;M m;
    for(size_t i=0;i<valid.size();i++){
        uint32_t words[4]{};auto& entry=Profile::entries[i];
        valid[i]=m.read(base+entry.rva,words,sizeof words)&&!memcmp(words,entry.words,sizeof words);
    }
    ready=has({Profile::Tick,Profile::Player,Profile::MainCamera,Profile::Viewport,Profile::Project,Profile::TransformPosition,
        Profile::ComponentObject,Profile::ObjectName,Profile::Pin,Profile::Unpin});
    uint32_t layout[4]{};
    ready=ready&&m.read(base+Profile::dictionaryLayout.rva,layout,sizeof layout)&&!memcmp(layout,Profile::dictionaryLayout.words,sizeof layout);
    __android_log_print(ANDROID_LOG_INFO,"Zako73","profile ready=%d globals=%llx",ready,(unsigned long long)Profile::globals);
    return ready;
}
uintptr_t tickAddress(uintptr_t module){return prepare(module)?module+Profile::entries[Profile::Tick].rva:0;}
Snapshot sample(uintptr_t module,bool drawing,bool wantTeam,float range){
    Snapshot output;output.sampledAt=now();
    auto fail=[&](const char* message){output.status=message;return output;};
    if(!prepare(module))return fail("7.3 SDK / native signature mismatch");
    M m;auto manager=world(m);output.world=manager;
    if(name(m,manager)!="IGCKGGHDHKB")return fail("7.3 waiting for world");
    auto actor=player(m);if(!actor)return fail("7.3 waiting for player");
    switchTick(m,manager,actor);
    if(wantTeam)team(m,manager,actor,output);
    Point origin;if(!position(m,actor,origin))return fail("7.3 player transform unavailable");
    auto camera=fn<uintptr_t(*)(void*)>(Profile::MainCamera)(nullptr);
    if(!live(m,camera)||name(m,camera)!="Camera")return fail("7.3 waiting for main camera");
    Viewport viewport{};fn<void(*)(uintptr_t,Viewport*,void*)>(Profile::Viewport)(camera,&viewport,nullptr);
    if(PositionEditor::enabled()&&has({Profile::AvatarPosition})){
        auto absolute=fn<Point(*)(void*)>(Profile::AvatarPosition)(nullptr);
        PositionEditor::sample(manager,0,{absolute.x,absolute.y,absolute.z},[&](SpawnLayout::Point p,SpawnLayout::Point& screen){
            Point relative{p.x-absolute.x+origin.x,p.y-absolute.y+origin.y,p.z-absolute.z+origin.z},projected{},result;
            fn<void(*)(uintptr_t,Point*,bool,Point*,void*)>(Profile::Project)(camera,&relative,false,&projected,nullptr);
            if(!toScreen(projected,viewport,result))return false;screen={result.x,result.y,result.z};return true;
        });
    }
    auto dictionary=pointer(m,manager+Profile::EntityDictionary),entries=pointer(m,dictionary+Profile::dictionaryEntries);
    uint64_t capacity=m.value<uint64_t>(entries+0x18);
    if(!entries||capacity>65536)return fail("7.3 entity dictionary unavailable");
    struct Cached {uint32_t runtime;double at;std::string name;};
    static std::unordered_map<uintptr_t,Cached> names;
    if(names.size()>8192)names.clear();
    unsigned nameBudget=8;
    for(uint64_t i=0;i<capacity;i++){
        auto entry=entries+0x20+size_t(i)*24;
        if(m.value<int>(entry)<0)continue;
        auto object=pointer(m,entry+16);if(!object)continue;
        auto runtime=m.value<uint32_t>(object+Profile::EntityRuntime);
        if(!runtime||runtime!=m.value<uint32_t>(entry+8))continue;
        auto kind=name(m,object);if(kind.empty())continue;
        bool character=kind=="ABNINHDJNFG";
        if(character)output.characters++;else output.others++;
        if(!drawing||object==actor)continue;
        Point at;if(!position(m,object,at))continue;
        float distance=std::hypot(std::hypot(at.x-origin.x,at.y-origin.y),at.z-origin.z);
        if(!std::isfinite(distance)||distance>range||output.entities.size()>=1024)continue;
        Point projected{},screen;
        fn<void(*)(uintptr_t,Point*,bool,Point*,void*)>(Profile::Project)(camera,&at,false,&projected,nullptr);
        if(!toScreen(projected,viewport,screen))continue;
        std::string display=kind;
        auto cached=names.find(object);
        if(cached!=names.end()&&cached->second.runtime==runtime)display=cached->second.name;
        if(nameBudget&&(cached==names.end()||cached->second.runtime!=runtime||now()-cached->second.at>5)){
            auto text=sceneName(m,object);if(!text.empty())display=std::move(text);
            names[object]={runtime,now(),display};--nameBudget;
        }
        int type=has({Profile::EntityType})?fn<int(*)(uintptr_t,void*)>(Profile::EntityType)(object,nullptr):-1;
        output.entities.push_back({object,m.value<uint32_t>(object+Profile::EntityConfig),runtime,type,character,display,{},screen,distance});
    }
    if(pointer(m,dictionary+Profile::dictionaryEntries)!=entries||world(m)!=manager)return fail("7.3 scene changed; resampling");
    output.ready=true;output.status="7.3 live entity drawing";
    {
        std::lock_guard<std::mutex> lock(partyMutex);
        lastTeam.world=output.world;lastTeam.team=output.team;lastTeam.teamReady=output.teamReady;
        lastTeam.ready=output.ready;lastTeam.sampledAt=output.sampledAt;
    }
    return output;
}
bool switchCharacter(int slot,uint64_t guid,uint32_t config){
    std::lock_guard<std::mutex> lock(partyMutex);
    if(!canRequestSwitch(lastTeam,slot,guid,config,now())||!has({Profile::Switch}))return false;
    pending={guid,lastTeam.world,config,slot,now()};return true;
}

void features(uintptr_t module,const std::array<Config,Count>& config,std::array<State,Count>& states,
              const std::deque<std::pair<int,int>>& commands,const std::string& builtin){
    for(int i=0;i<Count;i++)states[i]={false,false,0,config[i].enabled?"7.3 interface not verified; feature inactive":"Disabled"};
    if(config[CustomSky].enabled)states[CustomSky].message="7.3 sky compatibility adapter unavailable; disabled";
    if(!prepare(module))return;
    M m;auto actor=player(m);
    gameplay73(m,actor,config,states,commands,builtin);
    localChecks73(m,config,states,commands);
    states[MonsterCamp]=camp73(m,actor,config[MonsterCamp]);
    states[Flight]=flight(m,config[Flight],actor);
    static std::array<State,Count> last;
    static double next=0;
    if(now()<next){
        for(int i:{UidDisplay,WideAngle,ShowPaimon,RemoveFog,RemoveParticles})states[i]=last[i];
        return;
    }
    next=now()+.2;
    states[WideAngle]=fov(m,config[WideAngle]);
    states[ShowPaimon]=paimon(m,config[ShowPaimon].enabled);
    if(has({Profile::TextGet,Profile::TextSet,Profile::Find,Profile::Component,Profile::CreateString,Profile::ReflectionType,Profile::FindObject})){
        auto& c=config[UidDisplay];auto value=option(c,0,0)==1?c.text:std::string{};
        bool corner=updateText(m,uidCorner,c.enabled,value,false);
        bool profile=updateText(m,uidProfile,c.enabled&&option(c,1,1)!=0,value,true);
        states[UidDisplay]={true,c.enabled&&(corner||profile),uidCorner.calls+uidProfile.calls,
            !c.enabled?"Disabled":corner||profile?"7.3 UID text applied":"Waiting for UID component"};
    }
    bool fogApplied=fog(m,config[RemoveFog].enabled);
    bool effects=scanEffects(m,config[RemoveFog].enabled,config[RemoveParticles].enabled);
    states[RemoveFog]={fogApplied&&effects,config[RemoveFog].enabled&&fogApplied&&effects,hiddenCalls,
        !config[RemoveFog].enabled?"Disabled":fogApplied&&effects?"7.3 fog flags / cloud scan applied":"7.3 fog / cloud API unavailable"};
    states[RemoveParticles]={effects,config[RemoveParticles].enabled&&effects,hiddenCalls,
        !config[RemoveParticles].enabled?"Disabled":effects?"7.3 active particle scan applied":"7.3 particle API unavailable"};
    for(int i:{UidDisplay,WideAngle,ShowPaimon,RemoveFog,RemoveParticles})last[i]=states[i];
}
}
