#include <array>
#include <atomic>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>
#include <cstdlib>
#include <map>

#define ZAKO_DISPLAY_RUNTIME_TEST
namespace DisplayRuntimeTest {
uintptr_t resolve(uintptr_t);
bool fog=true;
std::vector<bool> writes;
uintptr_t manager=0x40000000,actor=0x40001000,entity=0x40002000,component=0x40005000;
int appearances=0,disappearances=0;
bool applyAppearance=true;
bool getFog(void*){return fog;}
void writeFog(bool value,void*){fog=value;writes.push_back(value);}
uintptr_t getActor(uintptr_t,void*){return actor;}
uintptr_t getEntity(void*){return entity;}
void appear(uintptr_t,void*,bool,void*);
void disappear(uintptr_t,void*,bool,void*);
}
namespace ConfigSearch {
struct Memory {
    static inline std::map<uintptr_t,std::vector<unsigned char>> blocks;
    bool read(uintptr_t address,void* output,size_t size){
        auto it=blocks.upper_bound(address);if(it==blocks.begin())return false;--it;
        size_t offset=address-it->first;if(offset+size>it->second.size())return false;
        memcpy(output,it->second.data()+offset,size);return true;
    }
    template<class T>T value(uintptr_t address){T result{};read(address,&result,sizeof result);return result;}
    template<class T>static void put(uintptr_t address,T value){
        auto& bytes=blocks[address];bytes.resize(sizeof value);memcpy(bytes.data(),&value,sizeof value);
    }
};
}
namespace GameFeatures {
struct PartyReply {uint64_t sequence=0;int error=0;double receivedAt=0;};
struct CameraStateBuffer {
    std::array<unsigned char,256> bytes{};
    bool overrideFov(float){return false;}
};
}
struct DobbyRegisterContext {
    struct {struct {struct {struct {float f1;} f;} q1;} regs;} floating;
};
namespace SafeHooks {
enum Group {DisplayFov,Paimon,Scene,PartySwitch,EffectsFog,EffectsParticles,EffectsClouds};
int install(Group,void*,void*,void**){return -1;}
int instrument(Group,void*,void(*)(void*,DobbyRegisterContext*)){return -1;}
void want(Group,bool){}
}
#include "entity/features/DisplayRuntime.hpp"
#include "entity/features/EffectsRuntime.hpp"
uint32_t mockPin(int,uintptr_t){static uint32_t next=1;return next++;}
void mockUnpin(uint32_t){}
bool mockEnabled(uintptr_t object,void*){
    ConfigSearch::Memory memory;return memory.value<uint8_t>(object+0x300)!=0;
}
void mockSetEnabled(uintptr_t object,bool value,void*){
    ConfigSearch::Memory::put(object+0x300,uint8_t(value));
}
uintptr_t DisplayRuntimeTest::resolve(uintptr_t rva){
    if(rva==0x4aa9f50)return reinterpret_cast<uintptr_t>(getFog);
    if(rva==0x9eebc1c)return reinterpret_cast<uintptr_t>(getActor);
    if(rva==0xabb1a20)return reinterpret_cast<uintptr_t>(getEntity);
    if(rva==0xabce594)return reinterpret_cast<uintptr_t>(appear);
    if(rva==0xabbed34)return reinterpret_cast<uintptr_t>(disappear);
    if(rva==0x47768d4)return reinterpret_cast<uintptr_t>(mockPin);
    if(rva==0x4776a54)return reinterpret_cast<uintptr_t>(mockUnpin);
    if(rva==0x9dd52c8||rva==0x8f03330)return reinterpret_cast<uintptr_t>(mockEnabled);
    std::abort();
}
void DisplayRuntimeTest::appear(uintptr_t,void*,bool,void*){
    ++appearances;
    if(applyAppearance)ConfigSearch::Memory::put(component+0x14c,uint8_t(1));
}
void DisplayRuntimeTest::disappear(uintptr_t,void*,bool,void*){
    ++disappearances;ConfigSearch::Memory::put(component+0x14c,uint8_t(0));
}
void managedClass(uintptr_t object,const char* name){
    ConfigSearch::Memory::put(object,object+0x100);
    ConfigSearch::Memory::put(object+0x150,object+0x200);
    auto& text=ConfigSearch::Memory::blocks[object+0x200];
    text.resize(128);memcpy(text.data(),name,strlen(name)+1);
}
void check(bool value,const char* message){
    if(!value){std::cerr<<message<<'\n';std::exit(1);}
}
bool stateArg=false,cdArg=false,specialArg=false;
int nyxArg=0,specialTypeArg=0;
bool originalSwitch(uintptr_t,uintptr_t,uintptr_t,int* reason,bool state,bool ignoreCd,bool special,int nyx,int specialType,void*){
    stateArg=state;cdArg=ignoreCd;specialArg=special;nyxArg=nyx;specialTypeArg=specialType;
    *reason=7;return false;
}
void writeDensity(float value,void*){
    ConfigSearch::Memory::put(DisplayRuntime::base+0x10000+0xec0,value);
}
int responseOriginalCalls=0,responseOriginalCode=0,localFailureOriginalCalls=0,localFailureOriginalReason=0;
void originalReply(uintptr_t,uintptr_t object,void*){
    ConfigSearch::Memory memory;
    ++responseOriginalCalls;responseOriginalCode=memory.value<int>(object+0x18);
}
void originalFail(int reason,void*){++localFailureOriginalCalls;localFailureOriginalReason=reason;}
int main(){
    using namespace DisplayRuntime;
    fogSupported=switchSupported=true;
    fogHook=true;fogSetter=DisplayRuntimeTest::writeFog;
    check(updateFog(true)&&!DisplayRuntimeTest::fog,"enabling fog removal applies false");
    setFog(true,nullptr);
    check(!DisplayRuntimeTest::fog,"weather cannot immediately restore fog while enabled");
    setFog(false,nullptr);
    check(updateFog(false)&&!DisplayRuntimeTest::fog,"disabling preserves latest weather request");
    DisplayRuntimeTest::fog=true;
    updateFog(true);
    auto enabledWrites=DisplayRuntimeTest::writes.size();
    for(int i=0;i<120;i++)updateFog(true);
    check(enabledWrites==DisplayRuntimeTest::writes.size(),"fog does not refresh rendering every frame");
    updateFog(false);
    check(DisplayRuntimeTest::fog,"repeated ticks must not overwrite the saved fog value");
    setFog(false,nullptr);setFog(true,nullptr);
    check(DisplayRuntimeTest::fog,"disabled hook passes through game changes");
    auto count=DisplayRuntimeTest::writes.size();updateFog(false);
    check(count==DisplayRuntimeTest::writes.size(),"disabled update does not keep restoring stale state");
    DobbyRegisterContext context{};context.floating.regs.q1.f.f1=.4f;
    fastSwitch=false;switchTime(nullptr,&context);
    check(context.floating.regs.q1.f.f1==.4f,"disabled switch option keeps original threshold");
    fastSwitch=true;switchTime(nullptr,&context);
    check(context.floating.regs.q1.f.f1<0,"enabled switch option removes positive local threshold");
    switchCheckOriginal=originalSwitch;
    int reason=0;
    check(!switchCheck(1,2,3,&reason,false,false,true,4,5,nullptr)&&cdArg&&!stateArg&&specialArg&&nyxArg==4&&specialTypeArg==5&&reason==7,
          "cooldown bypass preserves other checks, arguments, failure reason and return value");
    fastSwitch=false;
    switchCheck(1,2,3,&reason,true,false,false,0,0,nullptr);
    check(!cdArg&&stateArg,"disabled cooldown hook passes through original arguments");
    ConfigSearch::Memory memory;
    constexpr uintptr_t originalCooldown=0x1580cf30;
    ConfigSearch::Memory::put(base+originalCooldown,1050.f);
    switchHook=true;
    check(updateSwitch(true)&&memory.value<float>(base+originalCooldown)==1050.f,
          "local bypass no longer hides the real cooldown by zeroing the timer");
    uintptr_t response=0x60000000;
    managedClass(response,"DLCDNGJFKCF");
    ConfigSearch::Memory::put(response+0x18,409);
    switchReplyOriginal=originalReply;switchFailOriginal=originalFail;
    switchReply(1,response,nullptr);
    auto reply=DisplayRuntime::partyReply();
    check(reply.sequence==1&&reply.error==409&&reply.receivedAt>0&&responseOriginalCalls==1&&responseOriginalCode==409,
          "server rejection is recorded and forwarded unchanged exactly once");
    ConfigSearch::Memory::put(response+0x18,0);
    switchReply(1,response,nullptr);
    reply=DisplayRuntime::partyReply();
    check(reply.sequence==2&&reply.error==0&&switchServerFailures==1&&responseOriginalCalls==2,
          "a successful reply clears the latest rejection without counting it as failure");
    switchFail(12,nullptr);
    check(localFailureOriginalCalls==1&&localFailureOriginalReason==12&&switchLastLocalReason==12,
          "local cooldown failure keeps the game's original message handler");
    ConfigSearch::Memory::put(base+0x15d93308,base+0x10000);
    ConfigSearch::Memory::put(base+0x10000+0xec0,1.5f);
    auto& density=EffectsRuntime::fogSettings[2];
    density.original=reinterpret_cast<void*>(writeDensity);
    EffectsRuntime::Setting fixture[]={{0xc5380d0,0xec0,false,0}};
    fixture[0].original=reinterpret_cast<void*>(writeDensity);
    check(EffectsRuntime::updateSettings(memory,fixture,true)&&memory.value<float>(base+0x10000+0xec0)==0,"volumetric fog density is disabled");
    EffectsRuntime::updateSettings(memory,fixture,true);
    EffectsRuntime::updateSettings(memory,fixture,false);
    check(memory.value<float>(base+0x10000+0xec0)==1.5f,"fog density restores after repeated updates");
    density.saved=1.5f;density.held=true;
    EffectsRuntime::setFloat<2,false>(2.5f,nullptr);
    check(density.saved==2.5f&&memory.value<float>(base+0x10000+0xec0)==0,"weather updates are captured while density stays zero");
    EffectsRuntime::release(memory,density);
    check(memory.value<float>(base+0x10000+0xec0)==2.5f,"latest weather fog density restores");
    using namespace DisplayRuntimeTest;
    paimonSupported=true;
    ConfigSearch::Memory::put(base+0x158095a0,uintptr_t(0x50000000));
    ConfigSearch::Memory::put(0x50000000+0xace0,manager);
    managedClass(manager,"ActorManager");managedClass(actor,"GlobalActor");managedClass(component,"FNGHMAAEDLG");
    ConfigSearch::Memory::put(entity+0x1c0,uintptr_t(0x40003000));
    ConfigSearch::Memory::put(0x40003000+0x78,uintptr_t(0x40004000));
    ConfigSearch::Memory::put(0x40004000+0x18,uint64_t(63));
    ConfigSearch::Memory::put(0x40004000+0x20+34*8,component);
    ConfigSearch::Memory::put(component+0x14c,uint8_t(0));
    check(updatePaimon(memory,true)&&appearances==1,"Paimon uses the direct ActorManager without waiting for TickInter");
    nextPaimon={};updatePaimon(memory,true);
    check(appearances==1,"already-visible Paimon does not repeat appearance calls");
    check(!updatePaimon(memory,false)&&disappearances==1,"owned Paimon visibility restores on disable");
    applyAppearance=false;nextPaimon={};
    check(!updatePaimon(memory,true)&&paimonStatus=="Entity present; appearance request not applied",
          "an ignored appearance request is not reported as visible");
    EffectsRuntime::checked=true;EffectsRuntime::cloudsReady=true;EffectsRuntime::cloudHooks=true;
    EffectsRuntime::behaviourSetter=EffectsRuntime::rendererSetter=mockSetEnabled;
    EffectsRuntime::cloudsActive=true;
    uintptr_t cloudObject=0x70000000,meshObject=0x70001000,unrelated=0x70002000;
    for(auto object:{cloudObject,meshObject,unrelated}){
        ConfigSearch::Memory::put(object+0x10,object+0x1000);
        ConfigSearch::Memory::put(object+0x300,uint8_t(1));
    }
    EffectsRuntime::hideCloud(memory,cloudObject,false);
    EffectsRuntime::hideCloud(memory,meshObject,true);
    check(!mockEnabled(cloudObject,nullptr)&&!mockEnabled(meshObject,nullptr),
          "volumetric cloud and fallback cloud mesh are both disabled");
    EffectsRuntime::cloudBehaviour(cloudObject,true,nullptr);
    EffectsRuntime::cloudRenderer(meshObject,true,nullptr);
    EffectsRuntime::cloudRenderer(unrelated,true,nullptr);
    check(!mockEnabled(cloudObject,nullptr)&&!mockEnabled(meshObject,nullptr)&&mockEnabled(unrelated,nullptr),
          "cloud re-enable is suppressed without disabling unrelated renderers");
    EffectsRuntime::updateClouds(memory,false);
    check(mockEnabled(cloudObject,nullptr)&&mockEnabled(meshObject,nullptr)&&EffectsRuntime::hiddenClouds.empty(),
          "cloud component and fallback mesh restore when fog removal is disabled");
    fogHook=false;noFog=false;fogCaptured=false;
    check(!updateFog(true)&&!noFog,"failed hook cannot report fog removal as enabled");
    switchHook=false;fastSwitch=false;
    check(!updateSwitch(true)&&!fastSwitch,"failed hook cannot report instant switching as enabled");
    std::cout<<"PASS display runtime fog restoration, weather override, switch threshold and hook failures\n";
}
