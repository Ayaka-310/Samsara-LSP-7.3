#pragma once
#include <unordered_map>
#include <deque>
#include <mutex>
#include <vector>
#include "DisplayRuntime.hpp"

namespace EffectsRuntime {
using namespace DisplayRuntime;
struct Entry {uintptr_t rva;uint32_t words[4];};
inline constexpr Entry entries[]={
    {0x9dd52c8,{0x16b27874,0x16b2b977,0x16b2b981,0xd65f03c0}},
    {0x4a838a8,{0xb4000120,0xf9400808,0xb40000e8,0xf9400109}},
    {0x8f03330,{0x16ee9fab,0x16ee9fb7,0x16ee9fc3,0xb40000c0}},
    {0x4aab210,{0xaa0003e8,0xb4000100,0xf9400900,0xb40000c0}},
    {0x84e4544,{0xf81e0ffe,0xa9014ff4,0xb006b154,0xaa0003f3}},
    {0xd6d49fc,{0xf81e0ffe,0xa9014ff4,0xf00421b4,0xaa0003f3}},
    {0x4aaa070,{0xb0089748,0x72001c1f,0xf9418508,0x1a9f07e9}},
    {0x4a8a2e0,{0xb0089848,0x5280360a,0x72001c1f,0xf9415908}},
    {0xc5380d0,{0xf004c2c8,0xf9418508,0xbd0ec100,0xd65f03c0}},
    {0xc538160,{0xf004c2c8,0xf9418508,0xbd0ef100,0xd65f03c0}},
    {0xc53841c,{0xf004c2c8,0xf9418500,0xbd0dcc00,0x163931ef}},
    {0xc5385b8,{0xf004c2c8,0xf9418508,0xbd0e9500,0xd65f03c0}},
    {0xc5385c8,{0xf004c2c8,0xf9418508,0xbd0e0900,0xd65f03c0}},
    {0xc53867c,{0xf004c2c8,0xf9418508,0xbd0e9100,0xd65f03c0}},
    {0xc5387e0,{0xf004c2c8,0xf9418508,0xbd0e3900,0xd65f03c0}},
    {0xc538874,{0xf004c2c8,0xf9418508,0xbd0e6100,0xd65f03c0}},
    {0xc5388b4,{0xf004c2c8,0xf9418508,0xbd0e7100,0xd65f03c0}},
    {0xc5388d4,{0xf004c2c8,0xf9418508,0xbd0e7900,0xd65f03c0}},
    {0xc5388f8,{0xf004c2c8,0xf9418508,0xbd0eb500,0xd65f03c0}},
    {0x4a89914,{0x72001c1f,0x900860e8,0x1a9f07e9,0x3918c109}},
    {0x4a898b8,{0xd0089848,0x52823289,0x72001c1f,0xf9418508}},
    {0x8e9a304,{0xa9be57fe,0xa9014ff4,0xb40003c0,0xf0064b68}},
    {0x8ffe48c,{0x52800021,0x172d5718,0xd10283ff,0xf9003bfe}},
    {0x47768d4,{0xa9bd5ffe,0xa90157f6,0xa9024ff4,0xaa0103f3}},
    {0x4776a54,{0xf81e0ffe,0xa9014ff4,0x2a0003f3,0xd0089ec2}},
    {0x43b4428,{0xa9bf4ffe,0xaa0003f3,0x94ddd103,0xaa0003e1}},
    {0x503e4d8,{0xd10143ff,0xf90013fe,0xa90357f6,0xa9044ff4}},
    {0x103057d4,{0x17dfe5ae,0x52800022,0x17dfe5ac,0x52800021}},
    {0x10304c44,{0x17dff4c3,0x17dff0aa,0x17dff4c4,0x17dff4c6}},
};
inline bool checked=false,fogReady=false,particlesReady=false;
inline bool cloudsReady=false;
inline bool exact(ConfigSearch::Memory& memory,uintptr_t rva){
    for(auto& entry:entries)if(entry.rva==rva){
        uint32_t words[4]{};
        return memory.read(base+rva,words,sizeof words)&&!memcmp(words,entry.words,sizeof words);
    }
    return false;
}
struct Setting {
    uintptr_t rva,offset;
    bool flag;
    float desired;
    void* original=nullptr;
    std::atomic<float> saved{0};
    std::atomic<bool> held{false};
    bool installed=false;
};
inline Setting fogSettings[]={
    {0x4aaa070,0xe7c,true,0},
    {0x4a8a2e0,0,true,0},
    {0xc5380d0,0xec0,false,0},
    {0xc538160,0xef0,false,0},
    {0xc53841c,0xdcc,false,0},
    {0xc5385b8,0xe94,false,0},
    {0xc5385c8,0xe08,false,0},
    {0xc53867c,0xe90,false,0},
    {0xc5387e0,0xe38,false,0},
    {0xc538874,0xe60,false,0},
    {0xc5388b4,0xe70,false,0},
    {0xc5388d4,0xe78,false,0},
    {0xc5388f8,0xeb4,false,0},
};
inline Setting particleSettings[]={
    {0x4a89914,0,true,0},
    {0x4a898b8,0x1194,true,1},
};
template<int I,bool Particle>inline Setting& setting(){
    if constexpr(Particle)return particleSettings[I];
    else return fogSettings[I];
}
template<int I,bool Particle>inline void setFloat(float value,void* method){
    auto& slot=setting<I,Particle>();
    if(slot.held){slot.saved=value;value=slot.desired;}
    reinterpret_cast<void(*)(float,void*)>(slot.original)(value,method);
}
template<int I,bool Particle>inline void setFlag(bool value,void* method){
    auto& slot=setting<I,Particle>();
    if(slot.held){slot.saved=value;value=slot.desired!=0;}
    reinterpret_cast<void(*)(bool,void*)>(slot.original)(value,method);
}
template<int I,bool Particle>inline bool install(){
    auto& slot=setting<I,Particle>();
    if(slot.installed)return true;
    auto replacement=slot.flag?reinterpret_cast<void*>(setFlag<I,Particle>):reinterpret_cast<void*>(setFloat<I,Particle>);
    if(SafeHooks::install(Particle?SafeHooks::EffectsParticles:SafeHooks::EffectsFog,
                         reinterpret_cast<void*>(base+slot.rva),replacement,&slot.original))return false;
    slot.installed=true;return true;
}
template<int I,bool Particle>inline bool installAll(){
    constexpr int size=Particle?std::size(particleSettings):std::size(fogSettings);
    if constexpr(I==size)return true;
    else return install<I,Particle>()&&installAll<I+1,Particle>();
}
inline uintptr_t field(ConfigSearch::Memory& memory,Setting& slot){
    if(slot.rva==0x4a89914)return base+0x156a5630;
    if(slot.rva==0x4a8a2e0){
        auto quality=memory.value<uintptr_t>(base+0x15d932b0);
        int index=memory.value<int>(quality+0x5c);
        auto array=memory.value<uintptr_t>(quality+0x40);
        if(!array||index<0||index>15)return 0;
        return array+index*0x1b0+0x104;
    }
    auto renderer=memory.value<uintptr_t>(base+0x15d93308);
    return renderer?renderer+slot.offset:0;
}
inline bool read(ConfigSearch::Memory& memory,Setting& slot,float& value){
    auto address=field(memory,slot);if(!address)return false;
    if(slot.flag){uint8_t raw=0;if(!memory.read(address,&raw,1)||raw>1)return false;value=raw;}
    else if(!memory.read(address,&value,sizeof value)||!std::isfinite(value))return false;
    return true;
}
inline void write(Setting& slot,float value){
    if(slot.flag)reinterpret_cast<void(*)(bool,void*)>(slot.original)(value!=0,nullptr);
    else reinterpret_cast<void(*)(float,void*)>(slot.original)(value,nullptr);
}
inline void release(ConfigSearch::Memory& memory,Setting& slot){
    if(!slot.held.exchange(false))return;
    float current=0;
    if(read(memory,slot,current)&&current==slot.desired)write(slot,slot.saved);
}
template<size_t N>inline bool updateSettings(ConfigSearch::Memory& memory,Setting(&slots)[N],bool enabled){
    bool complete=true;
    for(auto& slot:slots){
        if(!enabled){release(memory,slot);continue;}
        float current=0;
        if(!read(memory,slot,current)){complete=false;continue;}
        if(!slot.held){slot.saved=current;slot.held=true;}
        else if(current!=slot.desired)slot.saved=current;
        if(current!=slot.desired)write(slot,slot.desired);
    }
    return complete;
}
inline void verify(ConfigSearch::Memory& memory){
    if(checked)return;checked=true;
    fogReady=particlesReady=true;
    for(auto& slot:fogSettings)fogReady&=exact(memory,slot.rva);
    for(auto& slot:particleSettings)particlesReady&=exact(memory,slot.rva);
    for(auto rva:{0x8e9a304u,0x8ffe48cu,0x47768d4u,0x4776a54u,0x43b4428u,
                  0x503e4d8u,0x103057d4u,0x10304c44u})particlesReady&=exact(memory,rva);
    cloudsReady=true;
    for(auto rva:{0x8e9a304u,0x8ffe48cu,0x47768d4u,0x4776a54u,0x43b4428u,
                  0x9dd52c8u,0x4a838a8u,0x8f03330u,0x4aab210u,0x84e4544u,0xd6d49fcu})cloudsReady&=exact(memory,rva);
}
struct CloudRecord {uintptr_t native;uint32_t root;bool renderer,saved;};
inline std::unordered_map<uintptr_t,CloudRecord> hiddenClouds;
inline std::deque<std::pair<uintptr_t,uintptr_t>> cloudCleanup;
inline std::mutex cloudMutex;
inline std::atomic<bool> cloudsActive{false};
inline bool cloudHooks=false;
inline void(*behaviourSetter)(uintptr_t,bool,void*)=nullptr;
inline void(*rendererSetter)(uintptr_t,bool,void*)=nullptr;
inline uintptr_t cloudTypes[4]{},cloudArray=0;
inline uint32_t cloudTypeRoots[4]{},cloudArrayRoot=0;
inline uint64_t cloudCursor=0,cloudCount=0;
inline unsigned cloudStage=0;
inline uint64_t cloudVisits=0;
inline auto nextClouds=std::chrono::steady_clock::time_point{};
inline std::string cloudStatus="Disabled";
inline void cloudSet(uintptr_t object,bool value,void* method,bool renderer){
    {
        std::lock_guard<std::mutex> lock(cloudMutex);
        auto found=hiddenClouds.find(object);
        if(cloudsActive&&found!=hiddenClouds.end()&&found->second.renderer==renderer){
            found->second.saved=value;value=false;
        }
    }
    (renderer?rendererSetter:behaviourSetter)(object,value,method);
}
inline void cloudBehaviour(uintptr_t object,bool value,void* method){cloudSet(object,value,method,false);}
inline void cloudRenderer(uintptr_t object,bool value,void* method){cloudSet(object,value,method,true);}
inline void hideCloud(ConfigSearch::Memory& memory,uintptr_t object,bool renderer){
    if(!live(memory,object))return;
    auto native=memory.value<uintptr_t>(object+0x10);
    bool current=call<bool(*)(uintptr_t,void*)>(renderer?0x8f03330:0x9dd52c8)(object,nullptr);
    {
        std::lock_guard<std::mutex> lock(cloudMutex);
        auto found=hiddenClouds.find(object);
        if(found!=hiddenClouds.end()&&found->second.native!=native){
            unpin(found->second.root);hiddenClouds.erase(found);found=hiddenClouds.end();
        }
        if(found==hiddenClouds.end()){
            auto root=pin(object);if(!root)return;
            hiddenClouds.emplace(object,CloudRecord{native,root,renderer,current});
            cloudCleanup.emplace_back(object,native);
        }else if(current)found->second.saved=true;
    }
    if(current)(renderer?rendererSetter:behaviourSetter)(object,false,nullptr);
}
inline void clearCloudArray(){
    unpin(cloudArrayRoot);cloudArray=cloudCursor=cloudCount=0;
}
inline bool updateClouds(ConfigSearch::Memory& memory,bool enabled){
    verify(memory);
    if(!cloudsReady){cloudStatus="Cloud API mismatch";return false;}
    if(enabled&&!cloudHooks){
        if(SafeHooks::install(SafeHooks::EffectsClouds,reinterpret_cast<void*>(base+0x4a838a8),
                             reinterpret_cast<void*>(cloudBehaviour),reinterpret_cast<void**>(&behaviourSetter))||
           SafeHooks::install(SafeHooks::EffectsClouds,reinterpret_cast<void*>(base+0x4aab210),
                             reinterpret_cast<void*>(cloudRenderer),reinterpret_cast<void**>(&rendererSetter))){
            SafeHooks::want(SafeHooks::EffectsClouds,false);cloudStatus="Cloud hook unavailable";return false;
        }
        cloudHooks=true;
    }
    bool wasEnabled=cloudsActive.exchange(enabled);
    if(!enabled){
        clearCloudArray();
        for(unsigned budget=0;budget<32;budget++){
            uintptr_t object=0;CloudRecord saved{};
            {
                std::lock_guard<std::mutex> lock(cloudMutex);
                if(hiddenClouds.empty()){cloudCleanup.clear();break;}
                auto found=hiddenClouds.begin();object=found->first;saved=found->second;
                hiddenClouds.erase(found);
            }
            if(live(memory,object)&&memory.value<uintptr_t>(object+0x10)==saved.native){
                bool current=call<bool(*)(uintptr_t,void*)>(saved.renderer?0x8f03330:0x9dd52c8)(object,nullptr);
                if(!current)(saved.renderer?rendererSetter:behaviourSetter)(object,saved.saved,nullptr);
            }
            unpin(saved.root);
        }
        SafeHooks::want(SafeHooks::EffectsClouds,false);
        cloudStatus="Disabled";return true;
    }
    SafeHooks::want(SafeHooks::EffectsClouds,true);
    if(!wasEnabled){nextClouds={};cloudStage=0;}
    {
        std::lock_guard<std::mutex> lock(cloudMutex);
        size_t budget=std::min(size_t(16),cloudCleanup.size());
        while(budget--){
            auto item=cloudCleanup.front();cloudCleanup.pop_front();
            auto found=hiddenClouds.find(item.first);
            if(found==hiddenClouds.end()||found->second.native!=item.second)continue;
            if(!live(memory,item.first)||memory.value<uintptr_t>(item.first+0x10)!=item.second){
                unpin(found->second.root);hiddenClouds.erase(found);
            }else cloudCleanup.push_back(item);
        }
    }
    auto now=std::chrono::steady_clock::now();
    if(!cloudArray&&now>=nextClouds){
        nextClouds=now+std::chrono::milliseconds(750);
        const char* names[]={
            "UnityEngine.CloudRenderer, UnityEngine.CoreModule",
            "Cloud_Switcher, Assembly-CSharp",
            "Cloud_Switcher_ByHeight, Assembly-CSharp",
            "UnityEngine.VolumetricFogVolume, UnityEngine.CoreModule"};
        unsigned stage=cloudStage++%4;
        if(!cloudTypes[stage]){
            cloudTypes[stage]=managedType(memory,names[stage]);
            cloudTypeRoots[stage]=pin(cloudTypes[stage]);
        }
        if(!cloudTypeRoots[stage]){cloudStatus="Waiting for cloud type";return false;}
        cloudArray=call<uintptr_t(*)(uintptr_t,void*)>(0x8ffe48c)(cloudTypes[stage],nullptr);
        cloudArrayRoot=pin(cloudArray);
        cloudCount=memory.value<uint64_t>(cloudArray+0x18);cloudCursor=0;
        if(!cloudArrayRoot||cloudCount>100000){clearCloudArray();cloudStatus="Cloud collection unavailable";return false;}
    }
    auto deadline=now+std::chrono::microseconds(700);
    unsigned budget=32;
    while(cloudArray&&cloudCursor<cloudCount&&budget--){
        auto object=memory.value<uintptr_t>(cloudArray+0x20+cloudCursor++*8);
        auto kind=className(memory,object);
        if(kind=="CloudRenderer"||kind=="VolumetricFogVolume")hideCloud(memory,object,false);
        else if(kind=="Cloud_Switcher"||kind=="Cloud_Switcher_ByHeight"){
            uintptr_t meshOffset=kind=="Cloud_Switcher"?0x48:0x60;
            auto mesh=memory.value<uintptr_t>(object+meshOffset);
            auto cloud=memory.value<uintptr_t>(object+meshOffset+8);
            if(className(memory,mesh)=="MeshRenderer")hideCloud(memory,mesh,true);
            if(className(memory,cloud)=="CloudRenderer")hideCloud(memory,cloud,false);
        }
        ++cloudVisits;
        if(std::chrono::steady_clock::now()>=deadline)break;
    }
    if(cloudArray&&cloudCursor>=cloudCount)clearCloudArray();
    cloudStatus="Cloud layers / cloud sea / local fog volumes suppressed";
    return true;
}
inline auto nextFog=std::chrono::steady_clock::time_point{};
inline bool fogActive=false;
inline bool updateFog(ConfigSearch::Memory& memory,bool enabled){
    verify(memory);if(!fogReady)return false;
    if(enabled&&!installAll<0,false>()){SafeHooks::want(SafeHooks::EffectsFog,false);return false;}
    auto now=std::chrono::steady_clock::now();
    if(enabled&&fogActive&&now<nextFog)return true;
    nextFog=now+std::chrono::milliseconds(500);fogActive=enabled;
    bool applied=updateSettings(memory,fogSettings,enabled);
    SafeHooks::want(SafeHooks::EffectsFog,enabled);return applied;
}
struct Particle {
    uintptr_t native;
    uint32_t root;
    bool resume;
};
inline std::unordered_map<uintptr_t,Particle> stopped;
inline std::deque<std::pair<uintptr_t,uintptr_t>> cleanup;
inline std::mutex particleMutex;
inline std::atomic<bool> particlesActive{false};
inline bool particleHook=false;
inline void(*playOriginal)(uintptr_t,bool,void*)=nullptr;
inline uintptr_t particleType=0,particleArray=0;
inline uint32_t particleTypeRoot=0,particleArrayRoot=0;
inline uint64_t particleCursor=0,particleCount=0;
inline std::atomic<uint64_t> cleared{0};
inline auto nextParticles=std::chrono::steady_clock::time_point{};
inline std::string particleStatus="Disabled";
inline bool valid(ConfigSearch::Memory& memory,uintptr_t object){
    return live(memory,object)&&className(memory,object)=="ParticleSystem";
}
inline void stop(ConfigSearch::Memory& memory,uintptr_t object,bool resume){
    if(!valid(memory,object))return;
    auto native=memory.value<uintptr_t>(object+0x10);
    {
        std::lock_guard<std::mutex> lock(particleMutex);
        auto found=stopped.find(object);
        if(found!=stopped.end()&&found->second.native!=native){
            unpin(found->second.root);stopped.erase(found);found=stopped.end();
        }
        if(found==stopped.end()){
            auto root=pin(object);if(!root)return;
            stopped.emplace(object,Particle{native,root,resume});
            cleanup.emplace_back(object,native);
        }else if(resume)found->second.resume=true;
    }
    call<void(*)(uintptr_t,bool,int,void*)>(0x103057d4)(object,false,0,nullptr);
    ++cleared;
}
inline void play(uintptr_t object,bool children,void* method){
    if(!particlesActive){playOriginal(object,children,method);return;}
    ConfigSearch::Memory memory;
    stop(memory,object,true);
}
inline void clearArray(){
    unpin(particleArrayRoot);particleArray=0;particleCount=particleCursor=0;
}
inline bool updateParticles(ConfigSearch::Memory& memory,bool enabled){
    verify(memory);if(!particlesReady){particleStatus="Particle API mismatch";return false;}
    if(enabled){
        if(!installAll<0,true>()){particleStatus="Particle settings hook unavailable";return false;}
        if(!particleHook){
            if(SafeHooks::install(SafeHooks::EffectsParticles,reinterpret_cast<void*>(base+0x503e4d8),
                                 reinterpret_cast<void*>(play),reinterpret_cast<void**>(&playOriginal))){
                SafeHooks::want(SafeHooks::EffectsParticles,false);particleStatus="Particle playback hook unavailable";return false;
            }
            particleHook=true;
        }
    }
    bool wasEnabled=particlesActive.exchange(enabled);
    if(!enabled){
        updateSettings(memory,particleSettings,false);
        clearArray();
        unsigned budget=32;
        while(budget--){
            uintptr_t object=0;Particle saved{};
            {
                std::lock_guard<std::mutex> lock(particleMutex);
                if(stopped.empty()){cleanup.clear();break;}
                auto item=stopped.begin();object=item->first;saved=item->second;
                stopped.erase(item);
            }
            if(saved.resume&&valid(memory,object)&&memory.value<uintptr_t>(object+0x10)==saved.native)
                playOriginal(object,false,nullptr);
            unpin(saved.root);
        }
        SafeHooks::want(SafeHooks::EffectsParticles,false);
        std::lock_guard<std::mutex> lock(particleMutex);
        particleStatus=stopped.empty()?"Disabled":"Restoring particle playback";
        return true;
    }
    SafeHooks::want(SafeHooks::EffectsParticles,true);
    auto now=std::chrono::steady_clock::now();
    if(!wasEnabled)nextParticles={};
    {
        std::lock_guard<std::mutex> lock(particleMutex);
        size_t budget=std::min(size_t(16),cleanup.size());
        while(budget--){
            auto item=cleanup.front();cleanup.pop_front();
            auto found=stopped.find(item.first);
            if(found==stopped.end()||found->second.native!=item.second)continue;
            if(!live(memory,item.first)||memory.value<uintptr_t>(item.first+0x10)!=item.second){
                unpin(found->second.root);stopped.erase(found);
            }else cleanup.push_back(item);
        }
    }
    if(!particleArray&&now>=nextParticles){
        nextParticles=now+std::chrono::seconds(3);
        updateSettings(memory,particleSettings,true);
        if(!particleType){
            particleType=managedType(memory,"UnityEngine.ParticleSystem, UnityEngine.ParticleSystemModule");
            particleTypeRoot=pin(particleType);
        }
        if(!particleTypeRoot){particleStatus="Particle type unavailable";return false;}
        particleArray=call<uintptr_t(*)(uintptr_t,void*)>(0x8ffe48c)(particleType,nullptr);
        particleArrayRoot=pin(particleArray);
        particleCount=memory.value<uint64_t>(particleArray+0x18);particleCursor=0;
        if(!particleArrayRoot||particleCount>100000){clearArray();particleStatus="Invalid particle collection";return false;}
    }
    unsigned budget=32;
    auto deadline=std::chrono::steady_clock::now()+std::chrono::microseconds(700);
    while(particleArray&&particleCursor<particleCount&&budget--){
        auto object=memory.value<uintptr_t>(particleArray+0x20+particleCursor++*8);
        if(valid(memory,object)){
            bool playing=call<bool(*)(uintptr_t,void*)>(0x10304c44)(object,nullptr);
            if(playing)stop(memory,object,true);
        }
        if(std::chrono::steady_clock::now()>=deadline)break;
    }
    if(particleArray&&particleCursor>=particleCount)clearArray();
    particleStatus="CPU/GPU particles and trails disabled";
    return true;
}
}
