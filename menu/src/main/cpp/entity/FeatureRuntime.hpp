#pragma once
#include <array>
#include <string>
#include <cstdint>
#include <vector>
#include <cmath>
#include <cstring>
#include <algorithm>
struct AAssetManager;
namespace GameFeatures {
enum Feature { Aura1,Aura2,AttackElement,MonsterCamp,AutoChest,AutoPickup,StorySkip,StoryCamera,Flight,SilentAnchors,SilentPickup,Spawn,CustomSky,UidDisplay,WideAngle,ShowPaimon,RemoveFog,FastSwitch,RemoveParticles,Count };
struct Config {bool enabled=false;std::vector<float> values;std::string text,layoutFile;};
struct State {bool available=false,active=false;uint64_t calls=0;std::string message="Waiting for game";};
struct PartyReply {uint64_t sequence=0;int error=0;double receivedAt=0;};
struct CameraStateBuffer {
    alignas(16) std::array<unsigned char,0x168> bytes{};
    bool overrideFov(float requested){
        double original=0;std::memcpy(&original,bytes.data(),sizeof original);
        if(!std::isfinite(original)||original<=1||original>=179)return false;
        double target=std::clamp(std::isfinite(requested)?requested:75.f,30.f,120.f);
        std::memcpy(bytes.data(),&target,sizeof target);return true;
    }
};
enum Action {Start,Stop,Scan,Clear,Restore,Preview,Apply,LoadLayout,StopLayout,Generate,BuiltinLayout,EditorReset,EditorBuiltin,EditorGenerate,ActionCount};
inline bool validAction(int feature,int action){
    return feature>=0&&feature<Count&&action>=Start&&action<ActionCount;
}
inline bool parseId(const std::string& text,uint32_t& id){
    uint64_t value=0;
    if(text.empty()||text.size()>10)return false;
    for(char c:text){if(c<'0'||c>'9')return false;value=value*10+unsigned(c-'0');if(value>UINT32_MAX)return false;}
    id=uint32_t(value);return id!=0;
}
#ifdef SAMSARA_HEADLESS
inline std::array<Config,Count> testConfigs;
inline void configure(int feature,const Config& config){if(feature>=0&&feature<Count)testConfigs[feature]=config;}
inline void command(int,int){}
inline State state(int){return {};}
inline bool wanted(){return false;}
inline PartyReply partyReply(){return {};}
#else
void configure(int,const Config&);
void command(int,int);
State state(int);
void tick(uintptr_t);
bool wanted();
PartyReply partyReply();
void storage(const std::string&);
void assets(AAssetManager*);
#endif
}
