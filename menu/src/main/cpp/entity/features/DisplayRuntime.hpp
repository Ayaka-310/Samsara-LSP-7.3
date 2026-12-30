#pragma once
#include <array>
#include <atomic>
#include <chrono>
#include <cstring>
#include <cmath>
#include <string>
#include <limits>
#include <mutex>
#ifndef ZAKO_DISPLAY_RUNTIME_TEST
#include "../FeatureRuntime.hpp"
#include "config_search.h"
#include "safe_hooks.h"
#endif
namespace DisplayRuntime {
struct Entry {uintptr_t rva;uint32_t words[4];};
inline constexpr Entry entries[]={
    {0xcdfb404,{0xa9be57fe,0xa9014ff4,0xd0044dc8,0xaa0103e2}},
    {0xbb4a72c,{0xf81e0ffe,0xa9014ff4,0xf004feb3,0x39619e68}},
    {0x10cc5c38,{0x39453000,0xd65f03c0,0xf81d0ffe,0xa90157f6}},
    {0xabbeb80,{0xf9406420,0xb50000c0,0xf0056248,0x52959c09}},
    {0xbb7a96c,{0x9e630100,0xd004e488,0x91389108,0xbd410d01}},
    {0x8e9a304,{0xa9be57fe,0xa9014ff4,0xb40003c0,0xf0064b68}},
    {0x8ffebbc,{0xf81f0ffe,0x52800021,0x972d554b,0xb4000120}},
    {0xabbeb6c,{0xb0056088,0xaa0003e1,0x3941dd08,0x7100051f}},
    {0xbb7a550,{0xd10383ff,0xfd0033ea,0x6d0723e9,0xa9087bfd}},
    {0x95777e8,{0xf81e0ffe,0xa9014ff4,0xb4000e20,0xf9400808}},
    {0x9003ae4,{0xb40000a0,0xf9400808,0xb4000068,0xb9409100}},
    {0x9003d44,{0xf81e0ffe,0xa9014ff4,0xb4000900,0xf9400808}},
    {0x8ffe494,{0xd10283ff,0xf9003bfe,0xa90857f6,0xa9094ff4}},
    {0x80e5bc4,{0x1726811b,0xf81e0ffe,0xa9014ff4,0x2a0203f4}},
    {0x9ee6638,{0xf81f0ffe,0x9005c828,0x39569d08,0x7100051f}},
    {0x9eebc1c,{0xf81e0ffe,0xa9014ff4,0xf005e193,0x394afa68}},
    {0xabb1a20,{0xa9bf4ffe,0xd0056048,0x3961f509,0x900562c8}},
    {0x4aa9f50,{0xf81e0ffe,0xa9014ff4,0xd0089748,0xb00899c9}},
    {0x4aa9f8c,{0xd0089748,0x72001c1f,0xf9418508,0x1a9f07e9}},
    {0xce0e804,{0x1e212000,0x54000b2d,0xf0045868,0xaa1d03e0}},
    {0x9577a00,{0x16d44009,0x16d4401b,0x16d44007,0x16d44020}},
    {0xabac65c,{0xa9bf4ffe,0xf0056068,0x3960ad09,0xb00562e8}},
    {0xabce594,{0xa9bd5ffe,0xa90157f6,0xa9024ff4,0xd0057ab6}},
    {0xabbed34,{0xf81c0ffe,0xa9015ff8,0xa90257f6,0xa9034ff4}},
    {0x43b4428,{0xa9bf4ffe,0xaa0003f3,0x94ddd103,0xaa0003e1}},
    {0x9577bc8,{0x16d442a1,0x16d4432d,0x16d4432f,0xf81f0ffe}},
    {0x9577678,{0x16d43f26,0x16d43f5a,0x16d43f98,0x16d43f58}},
    {0xcc4f228,{0xf9406c00,0xd65f03c0,0xf81e0ffe,0xa9014ff4}},
    {0xcc4f230,{0xf81e0ffe,0xa9014ff4,0xb40003a1,0xb9401029}},
    {0x47768d4,{0xa9bd5ffe,0xa90157f6,0xa9024ff4,0xaa0103f3}},
    {0x4776a54,{0xf81e0ffe,0xa9014ff4,0x2a0003f3,0xd0089ec2}},
    {0xc806d20,{0x1609f8bd,0x1609f8fe,0x1609f96e,0x9004ac88}},
    {0xc8055f4,{0xb40000a0,0xf9400808,0xb4000068,0xbd457100}},

};
inline constexpr Entry cameraEntries[]={
    {0xc805610,{0xb40001e0,0xf9400808,0xb40001a8,0x52a86669}},
    {0x7d7dae0,{0xfc180fee,0x6d0133ed,0x6d022beb,0x6d0323e9}},
};
inline bool cameraSupported=false,uidSupported=false,paimonSupported=false,fogSupported=false,switchSupported=false;
inline uintptr_t base=0;
inline bool checked=false,supported=false;
inline std::atomic<bool> wide{false};
inline std::atomic<float> angle{75};
inline std::atomic<uintptr_t> mainCamera{0};
inline std::atomic<uint64_t> fovCalls{0};
inline bool hooks=false;
inline void(*flushOriginal)(void*,void*,void*)=nullptr;
inline void(*setOriginal)(uintptr_t,float,void*)=nullptr;
inline std::atomic<float> requested{0},applied{0};
inline uintptr_t cameraOwner=0,cameraNative=0;
inline uint32_t cameraRoot=0;
template<class T>T call(uintptr_t rva){
#ifdef ZAKO_DISPLAY_RUNTIME_TEST
    return reinterpret_cast<T>(DisplayRuntimeTest::resolve(rva));
#else
    return reinterpret_cast<T>(base+rva);
#endif
}
inline bool live(ConfigSearch::Memory& m,uintptr_t object){return object&&m.value<uintptr_t>(object+0x10)!=0;}
inline uint32_t pin(uintptr_t object){return object?call<uint32_t(*)(int,uintptr_t)>(0x47768d4)(3,object):0;}
inline void unpin(uint32_t& root){if(root)call<void(*)(uint32_t)>(0x4776a54)(root);root=0;}
inline uintptr_t string(const std::string& text){return call<uintptr_t(*)(const char*)>(0x43b4428)(text.c_str());}
inline bool sameText(ConfigSearch::Memory& m,uintptr_t a,uintptr_t b){
    if(a==b)return true;if(!a||!b)return false;
    int n=m.value<int>(a+0x10);if(n<0||n>4096||n!=m.value<int>(b+0x10))return false;
    std::array<char16_t,4096> left{},right{};
    return m.read(a+0x14,left.data(),n*2)&&m.read(b+0x14,right.data(),n*2)&&!memcmp(left.data(),right.data(),n*2);
}
inline void flush(void* self,void* data,void* method){
    GameFeatures::CameraStateBuffer copy;
    if(wide.load()&&data){
        ConfigSearch::Memory memory;
        if(memory.read(reinterpret_cast<uintptr_t>(data),copy.bytes.data(),copy.bytes.size())&&copy.overrideFov(angle.load())){data=copy.bytes.data();++fovCalls;}
    }
    if(flushOriginal)flushOriginal(self,data,method);
}
inline void setFov(uintptr_t camera,float value,void* method){
    if(wide.load()&&camera==mainCamera.load()&&std::isfinite(value)&&value>1&&value<179){requested=value;value=angle.load();applied=value;++fovCalls;}
    if(setOriginal)setOriginal(camera,value,method);
}
inline auto nextProfileSearch=std::chrono::steady_clock::time_point{};
inline uintptr_t profileType=0,profileTypeV3=0;
inline uint32_t profileTypeRoot=0,profileTypeV3Root=0;
inline uintptr_t managedType(ConfigSearch::Memory& m,const char* name){
    auto result=call<uintptr_t(*)(uintptr_t,bool,bool,void*)>(0x8e9a304)(string(name),false,false,nullptr);
    if(!result)return 0;
    char type[64]{};auto klass=m.value<uintptr_t>(result);
    if(!m.read(m.value<uintptr_t>(klass+0x50),type,sizeof(type)-1))return 0;
    return !strcmp(type,"RuntimeType")||!strcmp(type,"MonoType")?result:0;
}
inline uintptr_t findProfile(ConfigSearch::Memory& m){
    auto now=std::chrono::steady_clock::now();
    if(now<nextProfileSearch)return 0;
    nextProfileSearch=now+std::chrono::seconds(3);
    if(!profileTypeV3){profileTypeV3=managedType(m,"MoleMole.MonoInLevelPlayerProfilePageV3, Assembly-CSharp");profileTypeV3Root=pin(profileTypeV3);}
    if(!profileType){profileType=managedType(m,"MoleMole.MonoInLevelPlayerProfilePage, Assembly-CSharp");profileTypeRoot=pin(profileType);}
    for(auto type:{profileTypeV3,profileType})if(type){
        auto page=call<uintptr_t(*)(uintptr_t,void*)>(0x8ffebbc)(type,nullptr);
        if(live(m,page)){auto field=m.value<uintptr_t>(page+0x68);if(live(m,field))return field;}
    }
    return 0;
}
struct Uid {
    uintptr_t component=0,native=0,original=0,last=0;
    uint32_t componentRoot=0,originalRoot=0,lastRoot=0;
    uint64_t calls=0;
    std::string lastValue;
    void clear(){unpin(componentRoot);unpin(originalRoot);unpin(lastRoot);component=native=original=last=0;lastValue.clear();}
    bool valid(ConfigSearch::Memory& m){return live(m,component)&&m.value<uintptr_t>(component+0x10)==native;}
    uintptr_t get(){return call<uintptr_t(*)(uintptr_t,void*)>(0xcc4f228)(component,nullptr);}
    void set(uintptr_t value){call<void(*)(uintptr_t,uintptr_t,void*)>(0xcc4f230)(component,value,nullptr);}
    bool update(ConfigSearch::Memory& m,const char* path,bool enabled,const std::string& text,bool profilePage=false){
        if(!uidSupported)return false;
        if(component&&!valid(m))clear();
        if(!enabled){if(component){if(sameText(m,get(),last))set(original);clear();}return false;}
        if(!component){
            auto object=call<uintptr_t(*)(uintptr_t,void*)>(0x9577bc8)(string(path),nullptr);
            if(live(m,object))component=call<uintptr_t(*)(uintptr_t,uintptr_t,void*)>(0x9577678)(object,string("Text"),nullptr);
            if(profilePage&&!component){
                for(auto name:{"MonoInLevelPlayerProfilePageV3(Clone)","MonoInLevelPlayerProfilePage(Clone)","PlayerProfilePageV3","PlayerProfilePage"}){
                    if(!live(m,object))object=call<uintptr_t(*)(uintptr_t,void*)>(0x9577bc8)(string(name),nullptr);
                    if(!live(m,object))continue;
                    for(auto type:{"MoleMole.MonoInLevelPlayerProfilePageV3","MoleMole.MonoInLevelPlayerProfilePage"}){
                        auto page=call<uintptr_t(*)(uintptr_t,uintptr_t,void*)>(0x9577678)(object,string(type),nullptr);
                        if(live(m,page)){component=m.value<uintptr_t>(page+0x68);break;}
                    }
                    if(live(m,component))break;
                    object=0;
                }
            }
            if(profilePage&&!live(m,component))component=findProfile(m);
            if(!live(m,object)&&!live(m,component))return false;
            if(!component)component=call<uintptr_t(*)(uintptr_t,uintptr_t,void*)>(0x9577678)(object,string("Text"),nullptr);
            if(!live(m,component)){component=0;return false;}
            componentRoot=pin(component);native=m.value<uintptr_t>(component+0x10);
            original=get();originalRoot=pin(original);
        }
        auto current=get();
        if(last&&!sameText(m,current,last)){unpin(originalRoot);original=current;originalRoot=pin(original);}
        bool replace=!last||lastValue!=text;
        auto target=replace?string(text):last;
        if(!target)return false;
        if(!sameText(m,current,target)){set(target);++calls;}
        if(replace){unpin(lastRoot);last=target;lastRoot=pin(last);lastValue=text;}return true;
    }
};
inline Uid corner,profile;
inline auto nextUid=std::chrono::steady_clock::time_point{};
inline bool verify(uintptr_t module){
    if(checked)return supported;checked=true;base=module;ConfigSearch::Memory m;
    std::array<bool,std::size(entries)> valid{};
    for(size_t i=0;i<valid.size();i++){uint32_t words[4];auto& entry=entries[i];valid[i]=m.read(base+entry.rva,words,sizeof words)&&!memcmp(words,entry.words,sizeof words);}
    auto matches=[&](std::initializer_list<uintptr_t> addresses){
        for(auto address:addresses){bool found=false;for(size_t i=0;i<valid.size();i++)if(entries[i].rva==address){found=valid[i];break;}if(!found)return false;}return true;
    };
    uidSupported=matches({0x43b4428,0x9577bc8,0x9577678,0xcc4f228,0xcc4f230,0x47768d4,0x4776a54,0x95777e8,0x9003ae4,0x9003d44,0x8ffe494,0x80e5bc4,0x8e9a304,0x8ffebbc});
    paimonSupported=matches({0xabbeb6c,0xabbeb80,0x10cc5c38,0x9eebc1c,0xabb1a20,0xabce594,0xabbed34});
    fogSupported=matches({0x4aa9f50,0x4aa9f8c});
    switchSupported=matches({0xce0e804,0xbb7a550,0xbb7a96c,0xcdfb404,0xbb4a72c});
    cameraSupported=matches({0xc806d20,0xc8055f4,0x47768d4,0x4776a54});
    for(auto& entry:cameraEntries){uint32_t words[4];if(!m.read(base+entry.rva,words,sizeof words)||memcmp(words,entry.words,sizeof words))cameraSupported=false;}
    supported=true;return true;
}
inline uintptr_t paimonActor=0,paimonEntity=0;
inline bool paimonOwned=false,paimonVisible=false;
inline bool paimonInitial=false;
inline uint64_t paimonCalls=0;
inline std::string paimonStatus="Disabled";
inline auto nextPaimon=std::chrono::steady_clock::time_point{};
inline std::string className(ConfigSearch::Memory& m,uintptr_t object){
    char name[128]{};auto klass=m.value<uintptr_t>(object);
    if(!m.read(m.value<uintptr_t>(klass+0x50),name,sizeof(name)-1))return {};
    return name;
}
inline bool updatePaimon(ConfigSearch::Memory& m,bool enabled){
    if(!paimonSupported){paimonStatus="Paimon API mismatch";return false;}
    if(!enabled&&!paimonOwned){paimonVisible=false;paimonStatus="Disabled";return false;}
    auto now=std::chrono::steady_clock::now();
    if(enabled&&now<nextPaimon)return paimonVisible;
    nextPaimon=now+std::chrono::seconds(1);
    auto globals=m.value<uintptr_t>(base+0x158095a0);
    auto manager=m.value<uintptr_t>(globals+0xace0);
    if(className(m,manager)!="ActorManager"){paimonStatus="Waiting for ActorManager";return false;}
    auto actor=call<uintptr_t(*)(uintptr_t,void*)>(0x9eebc1c)(manager,nullptr);
    auto kind=className(m,actor);
    if(kind!="BaseActor"&&kind!="GlobalActor"){paimonStatus="Global actor unavailable: "+kind;return false;}
    paimonActor=actor;
    auto entity=call<uintptr_t(*)(void*)>(0xabb1a20)(nullptr);
    bool changed=entity!=paimonEntity;
    if(changed){paimonOwned=false;paimonVisible=false;paimonEntity=entity;}
    if(!entity){paimonStatus="Waiting for Paimon entity";return false;}
    auto holder=m.value<uintptr_t>(entity+0x1c0);
    auto components=m.value<uintptr_t>(holder+0x78);
    auto count=m.value<uint64_t>(components+0x18);
    auto component=count>34&&count<=256?m.value<uintptr_t>(components+0x20+34*8):0;
    if(className(m,component)!="FNGHMAAEDLG"){paimonStatus="Paimon visibility component unavailable";return false;}
    bool visible=m.value<uint8_t>(component+0x14c)!=0;
    if(changed)paimonInitial=visible;
    if(!enabled){
        if(paimonOwned)call<void(*)(uintptr_t,void*,bool,void*)>(0xabbed34)(actor,nullptr,true,nullptr);
        paimonOwned=paimonVisible=false;paimonStatus="Disabled";return false;
    }
    if(!visible){
        call<void(*)(uintptr_t,void*,bool,void*)>(0xabce594)(actor,nullptr,true,nullptr);
        paimonOwned=!paimonInitial;++paimonCalls;
        visible=m.value<uint8_t>(component+0x14c)!=0;
        if(!visible)nextPaimon=now+std::chrono::seconds(3);
    }
    paimonVisible=visible;paimonStatus=visible?"Paimon visibility confirmed":"Entity present; appearance request not applied";
    return visible;
}
inline std::atomic<bool> noFog{false},fastSwitch{false};
inline bool fogHook=false,switchHook=false;
inline std::atomic<uint64_t> switchTimeCalls{0},switchCheckCalls{0};
inline bool(*switchCheckOriginal)(uintptr_t,uintptr_t,uintptr_t,int*,bool,bool,bool,int,int,void*)=nullptr;
inline void(*switchReplyOriginal)(uintptr_t,uintptr_t,void*)=nullptr;
inline void(*switchFailOriginal)(int,void*)=nullptr;
inline std::atomic<uint64_t> switchLocalFailures{0},switchServerFailures{0};
inline std::atomic<int> switchLastLocalReason{0};
inline std::mutex replyMutex;
inline GameFeatures::PartyReply latestReply;
inline GameFeatures::PartyReply partyReply(){
    std::lock_guard<std::mutex> lock(replyMutex);return latestReply;
}
inline void switchReply(uintptr_t owner,uintptr_t response,void* method){
    ConfigSearch::Memory memory;
    if(className(memory,response)=="DLCDNGJFKCF"){
        int error=memory.value<int>(response+0x18);
        {
            std::lock_guard<std::mutex> lock(replyMutex);
            latestReply={latestReply.sequence+1,error,std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count()};
        }
        if(error)++switchServerFailures;
#ifndef ZAKO_DISPLAY_RUNTIME_TEST
        __android_log_print(ANDROID_LOG_INFO,"ZakoParty","server reply code=%d; failures=%llu",error,static_cast<unsigned long long>(switchServerFailures.load()));
#endif
    }
    switchReplyOriginal(owner,response,method);
}
inline void switchFail(int reason,void* method){
    switchLastLocalReason=reason;++switchLocalFailures;
#ifndef ZAKO_DISPLAY_RUNTIME_TEST
    __android_log_print(ANDROID_LOG_INFO,"ZakoParty","local switch rejected reason=%d",reason);
#endif
    switchFailOriginal(reason,method);
}
inline std::atomic<bool> fogCaptured{false},fogOriginal{false};
inline void(*fogSetter)(bool,void*)=nullptr;
inline void setFog(bool value,void* method){
    if(noFog){fogOriginal=value;fogCaptured=true;value=false;}
    fogSetter(value,method);
}
inline bool updateFog(bool enabled){
    if(!fogSupported)return false;
    if(enabled&&!fogHook){
        if(SafeHooks::install(SafeHooks::Scene,(void*)(base+0x4aa9f8c),(void*)setFog,(void**)&fogSetter))return false;
        fogHook=true;
    }
    bool wasEnabled=noFog.exchange(enabled);
    if(enabled&&!wasEnabled){
        fogOriginal=call<bool(*)(void*)>(0x4aa9f50)(nullptr);fogCaptured=true;
        fogSetter(false,nullptr);
    }else if(!enabled&&fogCaptured.exchange(false))fogSetter(fogOriginal.load(),nullptr);
    SafeHooks::want(SafeHooks::Scene,enabled);
    return true;
}
inline void switchTime(void*,DobbyRegisterContext* context){
    if(fastSwitch){context->floating.regs.q1.f.f1=-std::numeric_limits<float>::infinity();++switchTimeCalls;}
}
inline bool switchCheck(uintptr_t current,uintptr_t target,uintptr_t data,int* reason,bool state,bool ignoreCd,bool special,int nyx,int specialType,void* method){
    if(fastSwitch){ignoreCd=true;++switchCheckCalls;}
    return switchCheckOriginal(current,target,data,reason,state,ignoreCd,special,nyx,specialType,method);
}
inline bool updateSwitch(bool enabled){
    if(!switchSupported)return false;
    if(enabled&&!switchHook){
        if(SafeHooks::instrument(SafeHooks::PartySwitch,(void*)(base+0xce0e804),switchTime))return false;
        if(SafeHooks::install(SafeHooks::PartySwitch,(void*)(base+0xbb7a550),(void*)switchCheck,(void**)&switchCheckOriginal)){
            SafeHooks::want(SafeHooks::PartySwitch,false);return false;
        }
        if(SafeHooks::install(SafeHooks::PartySwitch,(void*)(base+0xcdfb404),(void*)switchReply,(void**)&switchReplyOriginal)||
           SafeHooks::install(SafeHooks::PartySwitch,(void*)(base+0xbb4a72c),(void*)switchFail,(void**)&switchFailOriginal)){
            SafeHooks::want(SafeHooks::PartySwitch,false);return false;
        }
        switchHook=true;
    }
    fastSwitch=enabled;SafeHooks::want(SafeHooks::PartySwitch,enabled);return true;
}
inline bool updateCamera(ConfigSearch::Memory& m,bool enabled,float target){
    if(!cameraSupported)return false;
    angle=std::clamp(std::isfinite(target)?target:75.f,30.f,120.f);
    if(enabled&&!hooks){
        if(SafeHooks::install(SafeHooks::DisplayFov,(void*)(base+0x7d7dae0),(void*)flush,(void**)&flushOriginal))return false;
        if(SafeHooks::install(SafeHooks::DisplayFov,(void*)(base+0xc805610),(void*)setFov,(void**)&setOriginal)){SafeHooks::want(SafeHooks::DisplayFov,false);return false;}
        hooks=true;
    }
    auto camera=enabled?call<uintptr_t(*)(void*)>(0xc806d20)(nullptr):0;
    if(!live(m,camera))camera=0;
    auto restore=[&]{
        if(cameraOwner&&live(m,cameraOwner)&&m.value<uintptr_t>(cameraOwner+0x10)==cameraNative){
            float current=call<float(*)(uintptr_t,void*)>(0xc8055f4)(cameraOwner,nullptr);
            if(setOriginal&&requested>1&&std::isfinite(current)&&fabs(current-applied)<.05f)setOriginal(cameraOwner,requested,nullptr);
        }
        unpin(cameraRoot);cameraOwner=0;requested=0;applied=0;
    };
    wide=false;
    if(cameraOwner!=camera)restore();
    mainCamera=camera;
    if(enabled&&camera){
        if(!cameraOwner){cameraOwner=camera;cameraNative=m.value<uintptr_t>(camera+0x10);cameraRoot=pin(camera);requested=call<float(*)(uintptr_t,void*)>(0xc8055f4)(camera,nullptr);}
        wide=true;applied=angle.load();setOriginal(camera,applied.load(),nullptr);
    }
    SafeHooks::want(SafeHooks::DisplayFov,enabled&&hooks);return !enabled||camera!=0;
}
}
