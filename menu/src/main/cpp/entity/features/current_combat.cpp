#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <cctype>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include "config_search.h"
#include "FeatureSession.hpp"
#include "dobby.h"
#include "safe_hooks.h"
#include "current_combat.h"
#include "mojing_ports.h"
#include "combat_extensions.h"
#include "current_components.h"
#include "current_combat_abi.h"
extern bool esp_phone_camera_state(float*);
extern "C" int esp_game_build_supported(uintptr_t);
extern void esp_reference_stick(void*,void*);
#define API extern "C" __attribute__((visibility("default")))
namespace Combat {
using Clock=std::chrono::steady_clock;
struct V{float x,y,z;};
std::atomic<bool> on[5]{};std::atomic<int> status[5]{};std::atomic<uint64_t> count[5]{};
// choice, gather range, radius, degrees/sec, limit, flight horizontal/vertical speed.
constexpr int flightHorizontal=5,flightVertical=6;
std::atomic<int> flightState{0};
std::atomic<float> option[7]{{0},{25},{3},{45},{8},{combatFlightDefaultSpeed},{combatFlightDefaultSpeed}};
uintptr_t base=0;std::atomic<uintptr_t> flightMotion{0};
std::atomic<uint64_t> playerAt{0};Clock::time_point last{},flightAt{};
uint64_t ms(){return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count();}
template<class F> F fn(uintptr_t r){return reinterpret_cast<F>(base+r);}
std::string cls(ConfigSearch::Memory&m,uintptr_t p){char name[128]{};if(!p||!m.read(m.value<uintptr_t>(m.value<uintptr_t>(p)+0x50),name,127))return {};return name;}
bool is(ConfigSearch::Memory&m,uintptr_t p,const char*n){return p&&cls(m,p)==n;}
bool live(ConfigSearch::Memory&m,uintptr_t p,const char*n){return is(m,p,n)&&m.value<uintptr_t>(p+0x10);}
bool valid(V v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z)&&fabsf(v.x)<1e6f&&fabsf(v.y)<1e6f&&fabsf(v.z)<1e6f;}
float distance(V a,V b){return hypotf(hypotf(a.x-b.x,a.y-b.y),a.z-b.z);}
bool active(ConfigSearch::Memory&m,uintptr_t p,const char*n){return live(m,p,n)&&fn<bool(*)(void*,void*)>(0x9dd52d0)((void*)p,nullptr);}
struct Hook{uintptr_t rva;void*replacement;void**original;};
bool install(int index,std::initializer_list<uintptr_t> calls,std::initializer_list<Hook> hooks={}){
 if(status[index]!=0)return status[index]>0;
 ConfigSearch::Memory m;
 if(!esp_game_build_supported(base)){status[index]=-1;on[index]=false;return false;}
 for(auto r:calls)if(!CombatAbi::matches(m,base,r)){status[index]=-1;on[index]=false;return false;}
 for(auto h:hooks)if(!CombatAbi::matches(m,base,h.rva)){status[index]=-1;on[index]=false;return false;}
 std::vector<uintptr_t> installed;
 for(auto h:hooks){if((index==0?SafeHooks::install(SafeHooks::Story,(void*)(base+h.rva),h.replacement,h.original):DobbyHook((void*)(base+h.rva),h.replacement,h.original))){
   for(auto r:installed){if(index==0)SafeHooks::rollback((void*)(base+r));else DobbyDestroy((void*)(base+r));}status[index]=-2;on[index]=false;return false;
 }installed.push_back(h.rva);}
 status[index]=1;return true;
}
namespace StoryCamera {
constexpr uintptr_t canSpawnEntry = 0x9127648;
constexpr uintptr_t resumeDisplacement = 0x9b3a224;
constexpr uintptr_t resetBehindAvatar = 0xa9d78c8;
constexpr uintptr_t getStateByType = 0x7d7bce0;
constexpr uintptr_t unspawnByType = 0x7d7ccf4;
constexpr uint64_t requestLifetime = 5000;
enum RestoreState { Idle, Queued, Called, Expired, Unavailable, FreeCamera, Denied };
std::atomic<bool> blockWanted{false};
std::atomic<int> hookState{0}, restoreState{Idle};
std::atomic<uint64_t> restoreAt{0}, blockedCount{0};
using CanSpawn = bool (*)(void*, void*, void*);
CanSpawn originalCanSpawn = nullptr;

uintptr_t currentController(ConfigSearch::Memory& m) {
    auto root = m.value<uintptr_t>(base + 0x158095a0);
    auto world = m.value<uintptr_t>(root + 0x9070);
    if (!is(m, world, "LFEMMJADHPE"))
        return 0;
    auto entity = m.value<uintptr_t>(world + 0x50);
    if (!is(m, entity, "BDBIBJBCPOJ"))
        return 0;
    auto controller = m.value<uintptr_t>(entity + 0x508);
    return is(m, controller, "BGMCJLBBGJF") ? controller : 0;
}

bool storyState(ConfigSearch::Memory& m, uintptr_t state, uintptr_t owner) {
    if (!owner || (!is(m, state, "NNDFIBODMKH") && !is(m, state, "NHKCCOOBKLG"))) {
        return false;
    }
    int type = m.value<int>(state + 0x198);
    return ((type == 4 && is(m, state, "NNDFIBODMKH")) ||
            (type == 5 && is(m, state, "NHKCCOOBKLG"))) &&
           CurrentComponents::same(m.value<uintptr_t>(state + 0x1a8), owner);
}

bool canSpawnHook(void* self, void* top, void* method) {
    bool result = originalCanSpawn(self, top, method);
    if (!result || !blockWanted || !on[0] || !FeatureSession::allowed())
        return result;
    ConfigSearch::Memory m;
    if (!storyState(m, (uintptr_t)self, currentController(m)))
        return result;
    // Refuse only the two dialogue camera states. The normal follow state and
    // all UnSpawn/interaction completion callbacks retain the game's behavior.
    blockedCount++;
    return false;
}

void tick(bool allowed) {
    if (!allowed) {
        blockWanted = false;
        if (restoreAt.exchange(0))
            restoreState = Denied;
    }
    auto requested = restoreAt.load();
    if (requested && ms() - requested >= requestLifetime) {
        restoreAt = 0;
        restoreState = Expired;
    }
    bool wanted = allowed && on[0] && blockWanted;
    if (wanted && hookState == 0) {
        ConfigSearch::Memory m;
        if (!esp_game_build_supported(base) || !CombatAbi::matches(m, base, canSpawnEntry)) {
            hookState = -1;
        } else if (SafeHooks::install(SafeHooks::StoryCamera, (void*)(base + canSpawnEntry),
                                      (void*)canSpawnHook, (void**)&originalCanSpawn)) {
            hookState = -2;
        } else {
            hookState = 1;
        }
    }
    SafeHooks::want(SafeHooks::StoryCamera, wanted && hookState == 1);
}

void restore(void* manager) {
    auto requested = restoreAt.load();
    if (!requested)
        return;
    // This callback runs on the live InteractionManager update, never on the
    // overlay thread and never through a cached managed object pointer.
    if (!restoreAt.exchange(0))
        return;
    if (ms() - requested >= requestLifetime) {
        restoreState = Expired;
        return;
    }
    if (!FeatureSession::allowed()) {
        restoreState = Denied;
        return;
    }
    if (esp_phone_camera_state(nullptr)) {
        restoreState = FreeCamera;
        return;
    }
    ConfigSearch::Memory m;
    if (!esp_game_build_supported(base) || !is(m, (uintptr_t)manager, "InteractionManager")) {
        restoreState = Unavailable;
        return;
    }
    for (auto entry : {resumeDisplacement, resetBehindAvatar, getStateByType, unspawnByType}) {
        if (!CombatAbi::matches(m, base, entry)) {
            restoreState = Unavailable;
            return;
        }
    }
    auto owner = currentController(m);
    auto cameraManager = m.value<uintptr_t>(owner + 0x370);
    if (!owner || !is(m, cameraManager, "CameraStateMgr") ||
        !live(m, m.value<uintptr_t>(cameraManager + 0x50), "Camera")) {
        restoreState = Unavailable;
        return;
    }
    uintptr_t states[2]{};
    for (int i = 0; i < 2; i++) {
        states[i] = fn<uintptr_t (*)(void*, int, void*)>(getStateByType)((void*)cameraManager,
                                                                         i + 4, nullptr);
        if (!storyState(m, states[i], owner) || m.value<int>(states[i] + 0x198) != i + 4) {
            restoreState = Unavailable;
            return;
        }
    }
    fn<void (*)(void*, void*)>(resumeDisplacement)(manager, nullptr);
    for (int i = 0; i < 2; i++) {
        if (m.value<uint8_t>(states[i] + 0x29)) {
            fn<void (*)(void*, int, void*)>(unspawnByType)((void*)cameraManager, i + 4, nullptr);
        }
    }
    fn<void (*)(float, bool, void*)>(resetBehindAvatar)(0.f, false, nullptr);
    restoreState = Called;
}
} // namespace StoryCamera

using Update=void(*)(void*,void*);Update interactionOriginal=nullptr,dialogOriginal=nullptr,timelineOriginal=nullptr,movieOriginal=nullptr,taskOriginal=nullptr,cgOriginal=nullptr;
std::atomic<uint64_t> storyScenes{0},storyCg{0};
std::map<uintptr_t,uint64_t> storyTimes;uint64_t choiceAt=0,dialogPoll=0;
bool due(uintptr_t p){auto now=ms();auto it=storyTimes.find(p);if(it!=storyTimes.end()&&now-it->second<1000)return false;if(storyTimes.size()>128)storyTimes.clear();storyTimes[p]=now;return true;}
std::atomic<uint64_t> storyUiCalls{0},storyManagerCalls{0},quickRequests{0},quickAccepted{0},quickCompleted{0};
std::atomic<int> storyReason{0};std::atomic<unsigned> storyEpoch{0};
uintptr_t liveModel=0,liveDialog=0,skipManager=0,skipGroup=0;uint64_t liveDialogAt=0,skipAt=0;unsigned skipAttempts=0,observedStoryEpoch=0;bool skipAccepted=false,optionsVisible=false;
void syncStory(){auto next=storyEpoch.load();if(next==observedStoryEpoch)return;observedStoryEpoch=next;liveModel=liveDialog=skipManager=skipGroup=0;liveDialogAt=skipAt=choiceAt=dialogPoll=0;skipAttempts=0;skipAccepted=optionsVisible=false;storyTimes.clear();storyReason=0;}

void advanceDialog(ConfigSearch::Memory&m,uintptr_t dialog){
 if(choiceAt&&ms()-choiceAt<1000){storyReason=3;return;}
 float protect=m.value<float>(dialog+0x90);if(!std::isfinite(protect)||protect>0){storyReason=4;return;}
 if(!is(m,liveModel,"DENCNEHDGBK")||ConfigSearch::Memory::address(m.value<uintptr_t>(liveModel+0x2e0))!=ConfigSearch::Memory::address(dialog)){storyReason=1;return;}
 if(!due(dialog))return;
 // This is the model input callback that invokes InteractionManager.DoTalkSkip.
 fn<void(*)(void*,void*)>(0xd1c6f8c)((void*)liveModel,nullptr);count[0]++;storyReason=6;
}
void dialogHook(void*self,void*method){
 dialogOriginal(self,method);if(!on[0]||!FeatureSession::allowed())return;syncStory();storyUiCalls++;
 if(ms()-dialogPoll<100)return;dialogPoll=ms();ConfigSearch::Memory m;auto p=(uintptr_t)self;if(!is(m,p,"DENCNEHDGBK"))return;
 auto dialog=m.value<uintptr_t>(p+0x2e0);if(!active(m,dialog,"MonoTalkDialog")){liveModel=liveDialog=0;liveDialogAt=0;optionsVisible=false;storyReason=1;return;}
 if(fn<bool(*)(void*,void*)>(0x108226fc)((void*)dialog,nullptr)){liveModel=liveDialog=0;liveDialogAt=0;optionsVisible=false;storyReason=2;return;}
 liveModel=p;liveDialog=dialog;liveDialogAt=ms();optionsVisible=false;
 auto group=(uintptr_t)fn<void*(*)(void*,void*)>(0x10822254)((void*)dialog,nullptr);
 if(active(m,group,"MonoGrpSelect")){
  int n=fn<int(*)(void*,void*)>(0x101e4220)((void*)group,nullptr);
  if(n>0){optionsVisible=true;storyReason=3;if(n>64||m.value<uint8_t>(group+0x3c)||!due(group))return;choiceAt=ms();
   fn<void(*)(void*,int,void*)>(0x101e3e2c)((void*)group,std::min(int(option[0].load()),n-1),nullptr);
   fn<void(*)(void*,void*)>(0x101e3e34)((void*)group,nullptr);count[0]++;return;}
 }
 if(!skipAccepted||ms()-skipAt>=1500)advanceDialog(m,dialog);
 {}
}
void interactionHook(void*self,void*method){
 interactionOriginal(self,method);StoryCamera::restore(self);if(!on[0]||!FeatureSession::allowed())return;syncStory();storyManagerCalls++;
 static uint64_t poll=0;auto now=ms();if(now-poll<100)return;poll=now;ConfigSearch::Memory m;
 if(!is(m,(uintptr_t)self,"InteractionManager"))return;
 auto group=(uintptr_t)fn<void*(*)(void*,void*)>(0x9b2a8ec)(self,nullptr);
 if(skipManager!=(uintptr_t)self||skipGroup!=group){if(skipManager==(uintptr_t)self&&skipAccepted){count[0]++;quickCompleted++;}skipManager=(uintptr_t)self;skipGroup=group;skipAt=0;skipAttempts=0;skipAccepted=false;}
 if(!liveDialog||now-liveDialogAt>500||!active(m,liveDialog,"MonoTalkDialog")){storyReason=1;{}return;}
 if(optionsVisible||(choiceAt&&now-choiceAt<1000)){storyReason=3;return;}
 if(!is(m,group,"EMIFIJGFMLO")){storyReason=7;advanceDialog(m,liveDialog);{}return;}
 auto actions=m.value<uintptr_t>(group+0x10);int n=m.value<int>(actions+0x18);if(!actions||n<=0||n>8192){storyReason=7;return;}
 if(skipAccepted){storyReason=8;if(now-skipAt>=1500)advanceDialog(m,liveDialog);{}return;}
 if(skipAttempts>=3|| (skipAt&&now-skipAt<1500)){advanceDialog(m,liveDialog);{}return;}
 skipAt=now;skipAttempts++;quickRequests++;
 // Use the game's eligibility check and completion/cleanup path.
 skipAccepted=fn<bool(*)(void*,void*)>(0x9b42c28)(self,nullptr);
 if(skipAccepted){quickAccepted++;storyReason=8;}else{storyReason=9;advanceDialog(m,liveDialog);}
 {}
}
void playback(void*self,bool timeline){
 ConfigSearch::Memory m;auto p=(uintptr_t)self;
 if(!is(m,p,timeline?"OILCKALPLBA":"JIGPCOKMBHI")||m.value<int>(p+(timeline?0x88:0x90))!=2)return;
 auto owner=m.value<uintptr_t>(p+0x20);if(!is(m,owner,"MFCLKHPEEMK")||!active(m,m.value<uintptr_t>(owner+0x268),"MonoInLevelCutScenePage"))return;
 float end=timeline?m.value<float>(p+0x8c):float(m.value<uint32_t>(p+0x78));
 if(!std::isfinite(end)||end<=0||end>86400||!due(p))return;
 fn<void(*)(void*,float,void*)>(timeline?0xed91b80:0xfc06620)(self,end,nullptr);count[0]++;storyScenes++;
}
void timelineHook(void*p,void*m){timelineOriginal(p,m);if(on[0]&&FeatureSession::allowed())playback(p,true);}
void movieHook(void*p,void*m){movieOriginal(p,m);if(on[0]&&FeatureSession::allowed())playback(p,false);}
void taskHook(void*self,void*method){
 taskOriginal(self,method);if(!on[0]||!FeatureSession::allowed())return;ConfigSearch::Memory m;auto p=(uintptr_t)self;
 if(!is(m,p,"EGHHFHCLIMM")&&!is(m,p,"FEJJDMNLAPE"))return;auto director=m.value<uintptr_t>(p+0x58);if(!live(m,director,"PlayableDirector")||fn<int(*)(void*,void*)>(0x129e14c8)((void*)director,nullptr)!=1)return;
 double duration=fn<double(*)(void*,void*)>(0x129e18f8)((void*)director,nullptr),time=fn<double(*)(void*,void*)>(0x129e18d0)((void*)director,nullptr);
 if(!std::isfinite(duration)||duration<=.05||duration>86400||!std::isfinite(time)||time<0||time>=duration-.02||!due(p))return;
 fn<void(*)(void*,double,void*)>(0x129e1870)((void*)director,duration-.01,nullptr);count[0]++;storyScenes++;
}
std::string text(ConfigSearch::Memory&m,uintptr_t p){if(!is(m,p,"String"))return {};int n=m.value<int>(p+0x10);if(n<=0||n>512)return {};std::u16string s(n,0);if(!m.read(p+0x14,s.data(),n*2))return {};std::string out;for(auto c:s)out+=c<128?char(std::tolower(c)):'?';return out;}
struct Video{uintptr_t native,path;bool requested;};std::map<uintptr_t,Video> videos;
void cgHook(void*self,void*method){
 cgOriginal(self,method);if(!on[0]||!FeatureSession::allowed())return;ConfigSearch::Memory m;auto p=(uintptr_t)self;if(!live(m,p,"CriwareMediaPlayer"))return;
 auto path=m.value<uintptr_t>(p+0x88),native=m.value<uintptr_t>(p+0x10);auto it=videos.find(p);
 if(it==videos.end()){if(videos.size()>=64)videos.clear();it=videos.emplace(p,Video{native,path,false}).first;}
 if(it->second.native!=native||it->second.path!=path)it->second={native,path,false};
 int state=fn<int(*)(void*,void*)>(0xc3845e0)(self,nullptr);if(state!=5){if(state==0||state==6||state==7)it->second.requested=false;return;}
 if(it->second.requested||!m.value<uintptr_t>(p+0x70))return;auto name=text(m,path);
 if(name.find("cg")==std::string::npos&&name.find("cutscene")==std::string::npos)return;
 it->second.requested=true;fn<void(*)(void*,void*)>(0xc3847dc)(self,nullptr);count[0]++;storyCg++;
}
bool installStory(){return install(0,{0x9b2a8ec,0x9b42c28,0x9dd52d0,0x108226fc,0x10822254,0x101e4220,0x101e3e2c,0x101e3e34,0xd1c6f8c,0x9b4d88c,0xed91b80,0xfc06620,0x129e14c8,0x129e18f8,0x129e18d0,0x129e1870,0xc3845e0,0xc3847dc},{{0x9b4dae4,(void*)interactionHook,(void**)&interactionOriginal},{0xd1c7c80,(void*)dialogHook,(void**)&dialogOriginal},{0xed91f1c,(void*)timelineHook,(void**)&timelineOriginal},{0xfc06494,(void*)movieHook,(void**)&movieOriginal},{0x939d5dc,(void*)taskHook,(void**)&taskOriginal},{0xc38527c,(void*)cgHook,(void**)&cgOriginal}});}
using Attack=void(*)(void*,uint32_t,void*,bool,void*,void*);Attack attackOriginal=nullptr;
constexpr uintptr_t attackEntry=0x961daf4,entityById=0x7e7e854,localPlayerEntity=0xabac65c;
void attackHook(void*self,uint32_t id,void*event,bool forced,void*context,void*method){
 if(on[1]&&id&&FeatureSession::allowed()){
  ConfigSearch::Memory m;
  auto root=m.value<uintptr_t>(base+0x158095a0);
  auto world=m.value<uintptr_t>(root+0x9070);
  if(is(m,world,"LFEMMJADHPE")){
   auto avatar=fn<uintptr_t(*)(void*)>(localPlayerEntity)(nullptr);
   auto target=fn<uintptr_t(*)(uintptr_t,uint32_t,void*)>(entityById)(world,id,nullptr);
   if(avatar&&target&&CurrentComponents::same(avatar,target)){count[1]++;return;}
  }
 }
 MojingPorts::attackElement(id,event);CombatExtensions::attack(self,id,event,forced,context,method,attackOriginal);
}
struct Camp{uint32_t id,value;};std::map<uintptr_t,Camp> camps;
uintptr_t body=0,bodyNative=0,flightOwner=0;bool gravity=true;V flightPosition{};
std::atomic<bool> up{false},down{false};std::atomic<float> stickX{0},stickY{0};std::atomic<uint64_t> stickAt{0};
void endFlight(ConfigSearch::Memory&m){if(body&&live(m,body,"Rigidbody")&&m.value<uintptr_t>(body+0x10)==bodyNative)fn<void(*)(void*,bool,void*)>(0x112f6420)((void*)body,gravity,nullptr);flightState=0;flightMotion=0;body=bodyNative=flightOwner=0;up=false;down=false;stickX=stickY=0;}
Update stickOriginal=nullptr;using Button=bool(*)(void*,void*,void*);using Release=void(*)(void*,void*,void*);
Button jumpOriginal=nullptr,sprintOriginal=nullptr;Release jumpUpOriginal=nullptr,sprintUpOriginal=nullptr;
void stickHook(void*self,void*method){stickOriginal(self,method);esp_reference_stick(self,method);if(!on[4]||!FeatureSession::allowed())return;ConfigSearch::Memory m;auto p=(uintptr_t)self;
 if(!m.value<uint8_t>(p+0x40)){stickX=stickY=0;stickAt=ms();return;}
 bool fixed=m.value<uint8_t>(p+0x58);float dx=m.value<float>(p+0x48)-m.value<float>(p+(fixed?0x70:0x68)),dy=m.value<float>(p+0x4c)-m.value<float>(p+(fixed?0x74:0x6c));
 float scale=m.value<float>(p+0xac),ratio=m.value<float>(p+0x2c);int width=m.value<int>(p+0xa4);
 if(!std::isfinite(scale)||scale<=0||width<=0||!std::isfinite(ratio)||ratio<=0||!std::isfinite(dx)||!std::isfinite(dy)){stickX=stickY=0;return;}
 float radius=ratio*width/scale,length=hypotf(dx,dy);if(!std::isfinite(radius)||radius<1||length>10000){stickX=stickY=0;return;}
 float factor=length<2?0:1/std::max(radius,length);stickX=dx*factor;stickY=dy*factor;stickAt=ms();
}
bool jumpHook(void*p,void*e,void*m){if(MojingPorts::flightInput(1,true))return false;if(on[4]&&FeatureSession::allowed()){up=true;return true;}return jumpOriginal(p,e,m);}
bool sprintHook(void*p,void*e,void*m){if(MojingPorts::flightInput(-1,true))return false;if(on[4]&&FeatureSession::allowed()){down=true;return true;}return sprintOriginal(p,e,m);}
void jumpUpHook(void*p,void*e,void*m){MojingPorts::flightInput(1,false);up=false;jumpUpOriginal(p,e,m);}
void sprintUpHook(void*p,void*e,void*m){MojingPorts::flightInput(-1,false);down=false;sprintUpOriginal(p,e,m);}
using MotionUpdate=void(*)(void*,float,void*);MotionUpdate motionOriginal=nullptr;
void motionHook(void*self,float dt,void*method){
 if(on[4]&&CurrentComponents::same(flightMotion.load(),(uintptr_t)self)&&ms()-playerAt.load()<300&&FeatureSession::allowed())return;
 motionOriginal(self,dt,method);MojingPorts::motion(self);
}
bool installFlight(){return install(4,{localPlayerEntity,0x112f641c,0x112f6420,0x112f60f4,0xbc1c388,0xc806d20,0x80e5930,0x9001f94},{{0xcf1ae7c,(void*)motionHook,(void**)&motionOriginal},{0xe36e240,(void*)stickHook,(void**)&stickOriginal},{0xcc73564,(void*)jumpHook,(void**)&jumpOriginal},{0xcc37224,(void*)sprintHook,(void**)&sprintOriginal},{0xcc73d4c,(void*)jumpUpHook,(void**)&jumpUpOriginal},{0xcc36268,(void*)sprintUpHook,(void**)&sprintUpOriginal}});}
void flight(ConfigSearch::Memory&m,uintptr_t avatar,V position,float dt){
 if(!on[4]||!avatar){if(body)endFlight(m);flightState=on[4]?2:0;return;}auto next=m.value<uintptr_t>(avatar+0x258);
 if(!live(m,next,"Rigidbody")){endFlight(m);flightState=3;return;}
 auto motion=CurrentComponents::movement(m,avatar);
 if(!motion){endFlight(m);flightState=4;return;}
 if(flightOwner!=avatar||body!=next||m.value<uintptr_t>(body+0x10)!=bodyNative){endFlight(m);body=next;bodyNative=m.value<uintptr_t>(body+0x10);flightOwner=avatar;gravity=fn<bool(*)(void*,void*)>(0x112f641c)((void*)body,nullptr);flightPosition=position;flightPosition.y+=.3f;}
 flightMotion=motion;
 // External coordinate teleport must not snap back to the previous flight point.
 if(distance(position,flightPosition)>5)flightPosition=position;
 float sx=ms()-stickAt.load()<250?stickX.load():0,sy=ms()-stickAt.load()<250?stickY.load():0;
 auto camera=(uintptr_t)fn<void*(*)()>(0xc806d20)();if((fabsf(sx)+fabsf(sy)>.001f)&&live(m,camera,"Camera")){
  auto transform=fn<void*(*)(void*,void*)>(0x80e5930)((void*)camera,nullptr);V forward=fn<V(*)(void*,void*)>(0x9001f94)(transform,nullptr);float length=hypotf(forward.x,forward.z);
  if(valid(forward)&&length>.001f){float step=option[flightHorizontal]*dt;flightPosition.x+=(forward.x*sy+forward.z*sx)/length*step;flightPosition.z+=(forward.z*sy-forward.x*sx)/length*step;}
 }
 flightPosition.y+=(int(up.load())-int(down.load()))*option[flightVertical]*dt;if(!valid(flightPosition)){on[4]=false;endFlight(m);flightState=5;return;}
 fn<void(*)(void*,bool,void*)>(0x112f6420)((void*)body,false,nullptr);V zero{};fn<void(*)(void*,V*,void*)>(0x112f60f4)((void*)body,&zero,nullptr);
 fn<void(*)(V,void*)>(0xbc1c388)(flightPosition,nullptr);count[4]++;flightState=1;
}
void tick(uintptr_t module,bool allowed){
 if(!base)base=module;if(!base)return;
 if(!allowed)for(auto&v:on)v=false;
 StoryCamera::tick(allowed);
 struct HookDemand{~HookDemand(){SafeHooks::want(SafeHooks::Story,on[0]||StoryCamera::restoreAt.load()!=0);}} hookDemand;
 bool work=StoryCamera::restoreAt.load()!=0;for(auto&v:on)work|=v.load();if(!work&&!CombatExtensions::needsAttack()&&!MojingPorts::needsAttack()&&!MojingPorts::needsMotion()&&camps.empty()&&!body)return;
 if((on[0]||StoryCamera::restoreAt.load()!=0)&&!installStory()&&StoryCamera::restoreAt.exchange(0))StoryCamera::restoreState=StoryCamera::Unavailable;
 if(on[1]||CombatExtensions::needsAttack()||MojingPorts::needsAttack())install(1,{entityById,localPlayerEntity},{{attackEntry,(void*)attackHook,(void**)&attackOriginal}});
 if(on[2])install(2,{0x95489fc,0xf9aa1e4});
 if(on[3])install(3,{0x9539234,0x9547ae8,0x9001238,0x9622ac0});
 if(on[4]||MojingPorts::needsMotion())installFlight();
 bool scene=on[2]||on[3]||on[4]||!camps.empty()||body;
 if(!scene)return;
 auto now=Clock::now();if(now-last<std::chrono::milliseconds(50))return;
 float dt=last.time_since_epoch().count()?std::clamp(std::chrono::duration<float>(now-last).count(),0.f,.1f):.05f;last=now;
 ConfigSearch::Memory m;auto root=m.value<uintptr_t>(base+0x158095a0),world=m.value<uintptr_t>(root+0x9070),list=m.value<uintptr_t>(world+0x180),array=m.value<uintptr_t>(list+0x10);int n=m.value<int>(list+0x18);
 auto id=m.value<uint32_t>(world+0x2a8);
 uintptr_t avatar=fn<uintptr_t(*)(void*)>(localPlayerEntity)(nullptr);
 if(!is(m,avatar,"PECHLEKMHDF")||m.value<uint32_t>(avatar+0x3f4)!=id)avatar=0;
 std::map<uintptr_t,uint32_t> present;
 if(avatar)present[avatar]=id;
 bool listValid=world&&array&&n>=0&&n<=65536&&uint64_t(n)<=m.value<uint64_t>(array+0x18);
 if(!camps.empty()&&listValid)for(auto& saved:camps){
  if(saved.first==avatar||(is(m,saved.first,"PECHLEKMHDF")&&m.value<uint32_t>(saved.first+0x3f4)==saved.second.id))present[saved.first]=saved.second.id;
 }
 playerAt=ms();
 for(auto it=camps.begin();it!=camps.end();){
  auto p=present.find(it->first);if(p==present.end()||p->second!=it->second.id){it=camps.erase(it);continue;}
  if(!on[2]||it->first!=avatar){fn<void(*)(void*,uint32_t,void*)>(0x95489fc)((void*)it->first,it->second.value,nullptr);it=camps.erase(it);}else ++it;
 }
 if(on[2]&&avatar){auto camp=fn<uint32_t(*)(uint32_t,void*)>(0xf9aa1e4)(m.value<uint32_t>(avatar+0x494),nullptr);if(camp!=4001){camps.emplace(avatar,Camp{id,camp});fn<void(*)(void*,uint32_t,void*)>(0x95489fc)((void*)avatar,4001,nullptr);count[2]++;}}
 V position{};if(avatar)position=fn<V(*)(void*,void*)>(0x9547ae8)((void*)avatar,nullptr);
 if(!avatar||!valid(position)){if(body)endFlight(m);if(on[4])flightState=!avatar?2:5;return;}
 flight(m,avatar,position,dt);
 if(!on[3]||!listValid)return;
 struct Candidate{uintptr_t p;uint32_t id;V position;float distance;};std::vector<Candidate> targets;
 for(int i=0;i<n;i++){
  auto e=m.value<uintptr_t>(array+32+i*8);if(!is(m,e,"GHADAKGCNPJ"))continue;V at=fn<V(*)(void*,void*)>(0x9547ae8)((void*)e,nullptr);float d=distance(at,position);if(!valid(at)||!std::isfinite(d)||d>option[1])continue;
  auto holder=m.value<uintptr_t>(e+0x1c0),components=m.value<uintptr_t>(holder+0x78);auto size=m.value<uint64_t>(components+0x18);bool living=false;if(size>256)continue;
  for(uint64_t j=0;j<size;j++){auto c=m.value<uintptr_t>(components+32+j*8);if(is(m,c,"EJKHKEGPOAJ")&&m.value<uintptr_t>(c+0x28)==e){float hp=fn<float(*)(void*,int,void*)>(0x9622ac0)((void*)c,1010,nullptr);living=std::isfinite(hp)&&hp>0;break;}}
  if(living)targets.push_back({e,m.value<uint32_t>(e+0x3f4),at,d});
 }
 std::sort(targets.begin(),targets.end(),[](auto&a,auto&b){return a.distance==b.distance?a.id<b.id:a.distance<b.distance;});if(targets.size()>size_t(option[4]))targets.resize(size_t(option[4]));
 std::sort(targets.begin(),targets.end(),[](auto&a,auto&b){return a.id<b.id;});float phase=float(ms()%3600000)*.001f*option[3]*.01745329252f;
 for(size_t i=0;i<targets.size();i++){
  auto&t=targets[i];auto transform=m.value<uintptr_t>(t.p+0x1f0);if(!live(m,transform,"Transform"))continue;V render{};fn<void(*)(void*,V*,void*)>(0x9001238)((void*)transform,&render,nullptr);if(!valid(render))continue;
  float angle=phase+6.2831853f*i/targets.size();V destination{position.x+cosf(angle)*option[2],position.y,position.z+sinf(angle)*option[2]};V local{render.x+destination.x-t.position.x,render.y+destination.y-t.position.y,render.z+destination.z-t.position.z};
  fn<void(*)(void*,V,V,bool,void*)>(0x9539234)((void*)t.p,local,destination,true,nullptr);V actual=fn<V(*)(void*,void*)>(0x9547ae8)((void*)t.p,nullptr);
  if(!valid(actual)||distance(actual,destination)>2){fn<void(*)(void*,V,V,bool,void*)>(0x9539234)((void*)t.p,render,t.position,true,nullptr);on[3]=false;status[3]=-3;break;}count[3]++;
 }
}
}
API void esp_combat_tick(uintptr_t base,int allowed){Combat::tick(base,allowed&&FeatureSession::allowed());}
API void esp_combat_stop(){for(auto&v:Combat::on)v=false;Combat::StoryCamera::blockWanted=false;if(Combat::StoryCamera::restoreAt.exchange(0))Combat::StoryCamera::restoreState=Combat::StoryCamera::Denied;}
API int esp_combat_get(int i){return i>=0&&i<5&&Combat::on[i];}
API void esp_combat_set(int i,int enabled){if(i<0||i>=5||(enabled&&(!FeatureSession::allowed()||Combat::status[i]<0)))return;if(i==4&&enabled)MojingPorts::set(MojingPorts::Glider,false);if(i==0&&Combat::on[0].load()!=(enabled!=0))Combat::storyEpoch++;Combat::on[i]=enabled!=0;}
API int esp_combat_status(int i){return i>=0&&i<5?Combat::status[i].load():-1;}
API uint64_t esp_combat_count(int i){return i>=0&&i<5?Combat::count[i].load():0;}
API float esp_combat_option(int i){return i>=0&&i<7?Combat::option[i].load():0;}
API void esp_combat_set_option(int i,float v){if(i<0||i>=7||!std::isfinite(v))return;const float lo[]={0,5,1,-180,1,.1f,.1f},hi[]={1,100,15,180,16,combatFlightMaxSpeed,combatFlightMaxSpeed};Combat::option[i]=std::clamp(v,lo[i],hi[i]);}

API int esp_combat_stick_install(){return Combat::base&&Combat::installFlight()?1:0;}

API int esp_combat_story_camera_blocked() {
    return Combat::StoryCamera::blockWanted.load();
}
API void esp_combat_story_camera_block(int enabled) {
    if (!enabled || FeatureSession::allowed())
        Combat::StoryCamera::blockWanted = enabled != 0;
}
API void esp_combat_story_camera_restore() {
    if (!FeatureSession::allowed()) {
        Combat::StoryCamera::restoreState = Combat::StoryCamera::Denied;
        return;
    }
    if (Combat::StoryCamera::restoreAt.load())
        return;
    Combat::StoryCamera::restoreState = Combat::StoryCamera::Queued;
    uint64_t expected = 0;
    Combat::StoryCamera::restoreAt.compare_exchange_strong(expected, Combat::ms());
}
API const char* esp_combat_story_camera_status() {
    static thread_local char text[320];
    const char* states[] = {"未请求恢复",
                            "等待游戏线程恢复相机",
                            "已调用相机恢复，请检查跟随",
                            "恢复请求超时，请回到游戏后重试",
                            "当前场景或相机入口不可用",
                            "请先关闭自由相机",
                            "恢复请求已取消"};
    int result = Combat::StoryCamera::restoreState.load();
    const char* block = !Combat::StoryCamera::blockWanted    ? "关闭"
                        : !Combat::on[0]                     ? "等待开启剧情跳过"
                        : Combat::StoryCamera::hookState < 0 ? "入口不可用"
                                                             : "开启";
    snprintf(text, sizeof text, "对话镜头拦截：%s | %llu 次\n%s", block,
             (unsigned long long)Combat::StoryCamera::blockedCount.load(),
             result >= 0 && result < 7 ? states[result] : states[0]);
    return text;
}
API const char* esp_combat_story_status(){
 static thread_local char text[320];const char*reasons[]={"等待对话","等待可见对话","对话已隐藏","等待选项完成","等待保护时间","等待继续提示","已提交对话推进","等待对话组","游戏已接受跳过请求","当前对话组不允许快速跳过，正常推进"};int reason=Combat::storyReason.load();auto total=Combat::count[0].load(),accounted=Combat::storyScenes.load()+Combat::storyCg.load()+Combat::quickCompleted.load();auto advances=total>accounted?total-accounted:0;
 snprintf(text,sizeof text,"快速跳过：请求 %llu / 接受 %llu / 完成 %llu\n对话 / 选项调用 %llu | 演出 %llu | CG %llu\n%s",(unsigned long long)Combat::quickRequests.load(),(unsigned long long)Combat::quickAccepted.load(),(unsigned long long)Combat::quickCompleted.load(),(unsigned long long)advances,(unsigned long long)Combat::storyScenes.load(),(unsigned long long)Combat::storyCg.load(),reason>=0&&reason<10?reasons[reason]:reasons[0]);return text;
}

API const char* esp_combat_flight_status(){
 if(Combat::status[4]==-1)return "版本或指令不匹配";
 if(Combat::status[4]==-2)return "挂钩安装失败";
 if(!Combat::on[4])return "已关闭";
 switch(Combat::flightState.load()){case 1:return "移动中";case 2:return "等待站场角色";case 3:return "等待角色刚体";case 4:return "等待移动组件";case 5:return "角色坐标异常";default:return "准备中";}
}

extern "C" int esp_combat_dialog_visible(){return Combat::on[0]&&Combat::liveDialog&&Combat::ms()-Combat::liveDialogAt<500;}
