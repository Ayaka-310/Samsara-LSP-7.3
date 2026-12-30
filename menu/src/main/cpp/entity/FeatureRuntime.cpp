#include "FeatureRuntime.hpp"
#include "Version73.hpp"
#include "features/PositionEditor.hpp"
#include <atomic>
#include <mutex>
#include <deque>
#include <cmath>
#include <filesystem>
#include <algorithm>
#include <android/log.h>
#include <android/asset_manager.h>
#include <android/imagedecoder.h>
#include <android/bitmap.h>
#include <android/data_space.h>
#include <dlfcn.h>
#include <fstream>
#include <unistd.h>
#if defined(__aarch64__)
#include "features/FeatureSession.hpp"
#include "features/DisplayRuntime.hpp"
#include "features/EffectsRuntime.hpp"
#include "features/current_combat.h"
#include "features/current_misc.h"
#include "features/current_spawn.h"
#include "features/combat_extensions.h"
#include "features/mojing_ports.h"
#include "features/aura_options.h"
#include "features/safe_hooks.h"
#include "features/config_search.h"
extern "C" int esp_game_build_supported(uintptr_t);
extern "C" int esp_self_install(uintptr_t);
extern "C" int esp_self_attack(uintptr_t,void*,void*,float,int);
extern "C" void esp_self_stop();
extern "C" int esp_self_restore_all(uintptr_t);
extern "C" void esp_self_prune(uintptr_t);
extern "C" int esp_self_calculated();
void samsara_silent_command(int,int,float,float,const char*);
void samsara_silent_options(float,float);
std::string samsara_silent_status();
unsigned samsara_silent_count();
void esp_anchor_tick(uintptr_t);
void esp_anchor_cancel();
namespace {
std::atomic<float> damageConfig[5]{{0},{1},{100},{10},{1}};
std::atomic<int> damagePrimary{0},damageSecondary{0};
std::atomic<unsigned> damageNearby{0},damageCalls{0},damageErrors{0};
}
extern "C" void esp_damage_config(float* out){for(int i=0;i<5;i++)out[i]=damageConfig[i];}
extern "C" void esp_damage_set(int enabled,int loop,int amount,float range,float frequency){
    damageConfig[0]=enabled;damageConfig[1]=loop;damageConfig[2]=amount;damageConfig[3]=range;damageConfig[4]=frequency;
}
extern "C" void esp_damage_stats(int nearby,int calls,int errors){damageNearby=nearby;damageCalls=calls;damageErrors=errors;}
extern "C" int esp_damage_element_get(){return damagePrimary;}
extern "C" int esp_damage_second_element_get(){return damageSecondary;}
extern "C" int esp_chest_guard_center(float*){return 0;}
extern "C" void esp_chest_guard_aura(int,float,float,float){}
bool esp_phone_camera_state(float*){return false;}
void esp_reference_stick(void*,void*){}
void esp_phone_teleport_to(float,float,float){__android_log_print(ANDROID_LOG_WARN,"SamsaraFeatures","Teleport action is outside the imported feature set");}
#include "features/AuraRuntime.hpp"
namespace PickupRange {
uintptr_t base=0;
int64_t millis(){return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();}
template<class T>T safeValue(uintptr_t p){ConfigSearch::Memory m;return m.value<T>(p);}
std::string managedName(uintptr_t p){
    ConfigSearch::Memory m;int n=m.value<int>(p+0x10);if(n<1||n>256)return {};
    std::u16string chars(n,0);if(!m.read(p+0x14,chars.data(),n*2))return {};
    std::string text;for(auto c:chars)text+=c<128?char(c):'?';return text;
}
#include "features/PickupRange.hpp"
}
int esp_silent_pickup_range(bool enabled){
    using namespace PickupRange;
    if(!enabled){PickupNative::silentUntil=0;return 0;}
    if(!FeatureSession::allowed())return -1;
    base=FeatureSession::module;PickupNative::silentUntil=millis()+1000;PickupNative::tick();
    SafeHooks::want(SafeHooks::Pickup,PickupNative::wanted());
    return PickupNative::state==2?1:PickupNative::state==3?-1:0;
}
#endif
namespace GameFeatures {
namespace {
std::mutex mutex;
std::array<Config,Count> settings,applied;
std::array<State,Count> states;
std::deque<std::pair<int,int>> actions;
std::atomic<bool> demand{false};
std::atomic<bool> initialized{false};
std::string skyRoot;
std::string builtinLayoutPath;
uint64_t skySequence=0;
void* skyHandle=nullptr;
float option(const Config& c,size_t i,float fallback=0){return i<c.values.size()&&std::isfinite(c.values[i])?c.values[i]:fallback;}
bool skyCommand(const Config& config,bool preview=false){
    if(skyRoot.empty())return false;
    if(config.enabled||preview){
        if(sysconf(_SC_PAGESIZE)!=4096)return false;
        Dl_info info{};
        if(!dladdr(reinterpret_cast<void*>(skyCommand),&info)||!info.dli_fname)return false;
        auto directory=std::filesystem::path(info.dli_fname).parent_path();
        setenv("SAMSARA_SKY_FILES",skyRoot.c_str(),1);
        setenv("SAMSARA_SKY_ADAPTER",(std::filesystem::path(skyRoot)/"sky-api-df9adcd1c998.so").string().c_str(),1);
        if(!skyHandle)skyHandle=dlopen((directory/"libsamsara_sky.so").c_str(),RTLD_NOW|RTLD_LOCAL);
        if(!skyHandle){__android_log_print(ANDROID_LOG_ERROR,"SamsaraFeatures","Sky runtime load failed: %s",dlerror());return false;}
    }
    auto generation=std::filesystem::path(skyRoot)/"generation-00000000-0000-0000-0000-000000000001";
    auto sequence=++skySequence;
    {std::ofstream out(generation/"sky_settings.txt");out<<sequence<<" 20 15 0 "<<int(option(config,0)==1)<<' '<<int(option(config,1,1)!=0)<<' '<<int(option(config,2,1)!=0);}
    auto control=std::filesystem::path(skyRoot)/"sky_control.txt",temp=control;temp+=".tmp";
    {std::ofstream out(temp);out<<sequence<<' '<<(config.enabled||preview?1:0)<<' '<<(preview?30:0)<<" -1";if(!out)return false;}
    return std::rename(temp.string().c_str(),control.string().c_str())==0;
}
#if defined(__aarch64__)
void configureAura(int index,const Config& c){
    using namespace AuraOptions;
    configure(index,FixedDamage,option(c,0,100));configure(index,Radius,option(c,1,10));
    float frequency=option(c,2,1);bool validFrequency=c.text.empty()||parseFrequency(c.text,frequency);
    configure(index,Frequency,frequency);configure(index,Loop,option(c,3,1));
    configure(index,RandomDamage,option(c,4));configure(index,MinimumDamage,option(c,5,1));
    configure(index,MaximumDamage,option(c,6,100));configure(index,RandomElement,option(c,7));
    unsigned mask=0;for(int i=0;i<8;i++)if(option(c,8+i,1))mask|=1u<<i;
    configure(index,ElementMask,float(mask));
    auto elem=[&](int i){return elements[std::clamp(int(option(c,i)),0,7)];};
    configure(index,PrimaryElement,float(elem(16)));configure(index,SecondaryElement,float(elem(17)));
    configure(index,TargetLimit,option(c,18,0));
    if(index==0){damagePrimary=elem(16);damageSecondary=elem(17);esp_damage_set(c.enabled&&validFrequency,int(option(c,3,1)),int(std::clamp(double(option(c,0,100)),1.0,2147483647.0)),option(c,1,10),frequency);}
    else MojingPorts::set(MojingPorts::OriginalAura,c.enabled&&validFrequency);
}
void apply(int feature,const Config& c,bool changed){
    switch(feature){
    case Aura1:case Aura2:configureAura(feature,c);break;
    case AttackElement:CombatExtensions::configure(CombatExtensions::Element,option(c,0,1));CombatExtensions::configure(CombatExtensions::RandomElement,option(c,1));CombatExtensions::set(CombatExtensions::AttackElement,c.enabled);break;
    case MonsterCamp:esp_combat_set(2,c.enabled);break;
    case AutoChest:case AutoPickup:esp_battle_collect_set(feature==AutoChest,c.enabled);break;
    case StorySkip:esp_combat_set_option(0,option(c,0));esp_combat_set(0,c.enabled);break;
    case StoryCamera:esp_combat_story_camera_block(c.enabled);break;
    case Flight:esp_combat_set_option(5,option(c,0,50));esp_combat_set_option(6,option(c,1,50));esp_combat_set(4,c.enabled);break;
    case SilentAnchors:case SilentPickup:
        if(c.enabled)samsara_silent_options(option(c,0,5),option(c,1,30));
        if(changed)samsara_silent_command(feature==SilentAnchors?2:3,c.enabled?0:2,option(c,0,5),option(c,1,30),c.text.c_str());break;
    case Spawn:
        if(c.layoutFile!=applied[Spawn].layoutFile&&!c.layoutFile.empty()){
            std::ifstream file(c.layoutFile,std::ios::binary);
            std::string text((std::istreambuf_iterator<char>(file)),{});
            SpawnLayout::Layout layout;if(SpawnLayout::parse(text,layout))PositionEditor::select(layout,c.layoutFile);
        }
        PositionEditor::configure(c.enabled&&option(c,7)!=0,{{option(c,1),option(c,2),option(c,3,3)},option(c,4),option(c,8,1)});
        if(changed){
            if(!c.enabled)SpawnRuntime::stopLoop();
            else {uint32_t id=0;if(parseId(c.text,id)){
                SpawnRuntime::Request r;r.configId=id;r.kind=option(c,0)==1?SpawnRuntime::Kind::Monster:SpawnRuntime::Kind::Gadget;
                r.offsetX=option(c,1);r.offsetY=option(c,2);r.offsetZ=option(c,3,3);r.yaw=option(c,4);
                r.syncNetwork=true;
                if(option(c,5))SpawnRuntime::startLoop(r,option(c,6,1));
            }}
        }else if(c.enabled&&option(c,5))SpawnRuntime::setLoopRate(option(c,6,1));break;
    case CustomSky:skyCommand(c);break;
    default:break;
    }
}
#endif
}
void storage(const std::string& root){
    auto path=std::filesystem::path(root)/"features";std::error_code ec;std::filesystem::create_directories(path,ec);
    if(!ec)setenv("SAMSARA_FEATURE_FILES",path.string().c_str(),1);
    skyRoot=(path/"sky").string();
    builtinLayoutPath=(path/"builtin-china.json").string();
}
void assets(AAssetManager* manager){
    if(skyRoot.empty()||!manager)return;
    if(auto layout=AAssetManager_open(manager,"layouts/china.json",AASSET_MODE_BUFFER)){
        std::ofstream output(builtinLayoutPath,std::ios::binary|std::ios::trunc);
        const auto size=AAsset_getLength(layout);
        if(auto buffer=AAsset_getBuffer(layout))output.write(static_cast<const char*>(buffer),size);
        AAsset_close(layout);
        output.close();
        std::ifstream file(builtinLayoutPath,std::ios::binary);std::string text((std::istreambuf_iterator<char>(file)),{});
        SpawnLayout::Layout parsed;if(SpawnLayout::parse(text,parsed))PositionEditor::select(parsed,builtinLayoutPath,true);
    }
    auto generation=std::filesystem::path(skyRoot)/"generation-00000000-0000-0000-0000-000000000001";
    std::error_code ec;std::filesystem::create_directories(generation,ec);if(ec)return;
    for(const char* name:{"sky_test.png","sky_figure.png","libsky_api_verified.so"}){
        bool library=std::string(name)=="libsky_api_verified.so";
        auto target=library?std::filesystem::path(skyRoot)/"sky-api-df9adcd1c998.so":generation/name;
        if(std::filesystem::is_regular_file(target))continue;
        std::string source=name;if(!library)source=source.substr(0,source.size()-4)+".webp";
        auto asset=AAssetManager_open(manager,(std::string("sky/")+source).c_str(),AASSET_MODE_STREAMING);
        if(!asset)continue;
        if(!library){
            AImageDecoder* decoder=nullptr;
            if(AImageDecoder_createFromAAsset(asset,&decoder)==ANDROID_IMAGE_DECODER_SUCCESS){
                auto header=AImageDecoder_getHeaderInfo(decoder);
                int width=AImageDecoderHeaderInfo_getWidth(header),height=AImageDecoderHeaderInfo_getHeight(header);
                if(width>0&&height>0&&width<=4096&&height<=4096){
                    AImageDecoder_setAndroidBitmapFormat(decoder,ANDROID_BITMAP_FORMAT_RGBA_8888);
                    AImageDecoder_setUnpremultipliedRequired(decoder,true);
                    std::vector<unsigned char> pixels(size_t(width)*height*4);
                    if(AImageDecoder_decodeImage(decoder,pixels.data(),width*4,pixels.size())==ANDROID_IMAGE_DECODER_SUCCESS){
                        auto temporary=target;temporary+=".tmp";std::ofstream output(temporary,std::ios::binary);
                        AndroidBitmapInfo info{};info.width=width;info.height=height;info.stride=width*4;info.format=ANDROID_BITMAP_FORMAT_RGBA_8888;info.flags=ANDROID_BITMAP_FLAGS_ALPHA_UNPREMUL;
                        int result=AndroidBitmap_compress(&info,ADATASPACE_SRGB,pixels.data(),ANDROID_BITMAP_COMPRESS_FORMAT_PNG,100,&output,[](void* context,const void* data,size_t size){auto& out=*static_cast<std::ofstream*>(context);out.write(static_cast<const char*>(data),size);return bool(out);});
                        output.close();if(result==ANDROID_BITMAP_RESULT_SUCCESS&&output)std::rename(temporary.string().c_str(),target.string().c_str());else std::filesystem::remove(temporary,ec);
                    }
                }
                AImageDecoder_delete(decoder);
            }
            AAsset_close(asset);continue;
        }
        std::ofstream output(target,std::ios::binary);char bytes[32768];int n;
        while((n=AAsset_read(asset,bytes,sizeof bytes))>0)output.write(bytes,n);
        AAsset_close(asset);
        output.close();
        if(library)std::filesystem::permissions(target,std::filesystem::perms::owner_read|std::filesystem::perms::owner_exec,std::filesystem::perm_options::replace,ec);
    }
    std::ofstream pointer(std::filesystem::path(skyRoot)/"active_generation.txt");pointer<<"00000000-0000-0000-0000-000000000001";
}
void configure(int feature,const Config& config){
    if(feature<0||feature>=Count)return;
    std::lock_guard<std::mutex> lock(mutex);settings[feature]=config;
    bool any=!actions.empty();for(auto& c:settings)any|=c.enabled;demand=any||initialized;
}
void command(int feature,int action){
    if(!validAction(feature,action))return;
    if(feature==Spawn)__android_log_print(ANDROID_LOG_INFO,"ZakoSpawn","Command queued: %d",action);
    std::lock_guard<std::mutex> lock(mutex);if(actions.size()<16)actions.emplace_back(feature,action);demand=true;
}
State state(int feature){std::lock_guard<std::mutex> lock(mutex);return feature>=0&&feature<Count?states[feature]:State{};}
PartyReply partyReply(){
#if defined(__aarch64__)
    return DisplayRuntime::partyReply();
#else
    return {};
#endif
}
bool wanted(){return demand;}
void tick(uintptr_t module){
#if defined(__aarch64__)
    if(module&&Version73::supported(module)){
        SafeHooks::Frame frame;
        std::array<Config,Count> local;
        std::deque<std::pair<int,int>> commands;
        {std::lock_guard<std::mutex> lock(mutex);local=settings;commands.swap(actions);}
        std::array<State,Count> next;
        Version73::features(module,local,next,commands,builtinLayoutPath);
        initialized=true;
        {std::lock_guard<std::mutex> lock(mutex);states=std::move(next);}
        return;
    }
    if(!module||!esp_game_build_supported(module))return;
    FeatureSession::module=module;NativeRuntime::state().base=module;initialized=true;
    SafeHooks::Frame frame;
    std::array<Config,Count> local;std::deque<std::pair<int,int>> commands;
    {std::lock_guard<std::mutex> lock(mutex);local=settings;commands.swap(actions);}
    SpawnRuntime::tick(module,true);
    for(int i=0;i<Count;i++){
        bool changed=local[i].enabled!=applied[i].enabled||local[i].values!=applied[i].values||local[i].text!=applied[i].text||local[i].layoutFile!=applied[i].layoutFile;
        if(changed)apply(i,local[i],local[i].enabled!=applied[i].enabled);applied[i]=local[i];
    }
    for(auto [feature,action]:commands){
        if(feature==Spawn){
            __android_log_print(ANDROID_LOG_INFO,"ZakoSpawn","Executing command=%d enabled=%d",action,local[Spawn].enabled);
            if(action==Generate||action==LoadLayout||action==BuiltinLayout||action==EditorGenerate)SpawnRuntime::stopLoop();
        }
        if(feature==StoryCamera&&action==Restore)esp_combat_story_camera_restore();
        if((feature==SilentAnchors||feature==SilentPickup)&&action==Scan)samsara_silent_command(feature==SilentAnchors?2:3,1,option(local[feature],0,5),option(local[feature],1,30),local[feature].text.c_str());
        if(feature==Spawn&&action==Clear)SpawnRuntime::enqueueClear();
        if(feature==Spawn&&action==Generate&&local[Spawn].enabled){
            auto& c=local[Spawn];uint32_t id=0;
            if(parseId(c.text,id)){
                SpawnRuntime::Request request;request.configId=id;
                request.kind=option(c,0)==1?SpawnRuntime::Kind::Monster:SpawnRuntime::Kind::Gadget;
                request.offsetX=option(c,1);request.offsetY=option(c,2);request.offsetZ=option(c,3,3);
                request.yaw=option(c,4);request.syncNetwork=true;SpawnRuntime::enqueue(request);
            }
        }
        if(feature==Spawn&&action==LoadLayout&&local[Spawn].enabled)
            SpawnRuntime::loadLayoutFile(local[Spawn].layoutFile,option(local[Spawn],0)==1?SpawnRuntime::Kind::Monster:SpawnRuntime::Kind::Gadget,true);
        if(feature==Spawn&&action==StopLayout)SpawnRuntime::stopLayout();
        if(feature==Spawn&&action==BuiltinLayout&&local[Spawn].enabled)
            SpawnRuntime::loadLayoutFile(builtinLayoutPath,SpawnRuntime::Kind::Gadget,true);
        if(feature==Spawn&&action==EditorReset)PositionEditor::reset();
        if(feature==Spawn&&action==EditorBuiltin)PositionEditor::selectBuiltin();
        if(feature==Spawn&&action==EditorGenerate&&local[Spawn].enabled)
            SpawnRuntime::loadLayoutFile(PositionEditor::path(),SpawnRuntime::Kind::Gadget,true);
        if(feature==CustomSky&&action==Preview)skyCommand(local[CustomSky],true);
    }
    CombatExtensions::tick(module,true);MojingPorts::tick(module,true);esp_combat_tick(module,1);esp_anchor_tick(module);SpawnRuntime::tick(module,true);
    float cfg[5];esp_damage_config(cfg);
    auto now=NativeRuntime::Clock::now();
    if(cfg[0]){if(NativeRuntime::cleanup(now)&&std::chrono::duration<float>(now-NativeRuntime::state().scanned).count()>=std::min(.05f,1.f/std::max(.001f,cfg[4]))){NativeRuntime::state().scanned=now;NativeRuntime::scan(cfg,now);}}
    else {if(NativeRuntime::state().active)NativeRuntime::reset();NativeRuntime::cleanup(now);}
    std::array<State,Count> next;
    for(int i=0;i<Count;i++){next[i].available=true;next[i].active=local[i].enabled;next[i].message=local[i].enabled?"Waiting for scene":"Disabled";}
    static auto nextSkyStatus=NativeRuntime::Clock::time_point{};
    static std::string skyStatus="Ready";
    if(now>=nextSkyStatus){
        nextSkyStatus=now+std::chrono::seconds(1);
        if(local[CustomSky].enabled){std::ifstream file(std::filesystem::path(skyRoot)/"sky_status.txt");std::string text;std::getline(file,text);skyStatus=text.empty()?"Ready":text;}
        else skyStatus="Disabled";
    }
    next[CustomSky].message=skyStatus;next[CustomSky].available=skyHandle!=nullptr||!local[CustomSky].enabled;
    if(sysconf(_SC_PAGESIZE)!=4096){next[CustomSky].available=false;next[CustomSky].active=false;next[CustomSky].message="Sky adapter requires 4KB memory pages";}
    next[Aura1].calls=damageCalls;next[Aura1].message=damageErrors?"Damage dispatch reported errors":damageCalls?"Damage submitted":"Ready";
    next[Aura2].message=MojingPorts::status(MojingPorts::OriginalAura);next[Aura2].calls=MojingPorts::calls(MojingPorts::OriginalAura);
    next[Aura2].active=MojingPorts::enabled(MojingPorts::OriginalAura);
    for(int aura:{Aura1,Aura2}){
        float frequency=option(local[aura],2,1);
        if(!local[aura].text.empty()&&!AuraOptions::parseFrequency(local[aura].text,frequency)){
            next[aura].active=false;next[aura].message="Custom frequency must be 0.001 - 1000 Hz";
        }else if(local[aura].enabled){
            next[aura].message+=" | "+std::to_string(frequency)+" Hz requested (game tick limited)";
        }
    }
    next[AttackElement].message=CombatExtensions::status(CombatExtensions::AttackElement);next[AttackElement].calls=CombatExtensions::calls(CombatExtensions::AttackElement);
    next[AttackElement].active=CombatExtensions::enabled(CombatExtensions::AttackElement);
    next[MonsterCamp].calls=esp_combat_count(2);next[MonsterCamp].active=esp_combat_get(2);next[MonsterCamp].message=esp_combat_status(2)<0?"Build/API mismatch":"Ready";
    next[StorySkip].message=esp_combat_story_status();next[StorySkip].calls=esp_combat_count(0);
    next[StorySkip].active=esp_combat_get(0);next[StorySkip].available=esp_combat_status(0)>=0;
    next[StoryCamera].message=esp_combat_story_camera_status();next[Flight].message=esp_combat_flight_status();next[Flight].calls=esp_combat_count(4);
    next[Flight].active=esp_combat_get(4);next[Flight].available=esp_combat_status(4)>=0;
    for(int i:{AutoChest,AutoPickup}){next[i].calls=esp_battle_collect_count(i==AutoChest);next[i].message=i==AutoPickup&&esp_battle_pickup_failed()?"Pickup hook unavailable":"Ready";}
    for(int i:{SilentAnchors,SilentPickup}){next[i].message=samsara_silent_status();next[i].calls=samsara_silent_count();}
    auto spawn=SpawnRuntime::snapshot();next[Spawn].message=spawn.message;next[Spawn].calls=spawn.owned;next[Spawn].available=spawn.supported;
    if(!spawn.lastSyncMessage.empty())next[Spawn].message+=" | "+spawn.lastSyncMessage;
    static std::string spawnLog;
    if(spawnLog!=next[Spawn].message){
        spawnLog=next[Spawn].message;
        __android_log_print(ANDROID_LOG_INFO,"ZakoSpawn","owned=%u supported=%d ready=%d: %s",
            spawn.owned,spawn.supported,spawn.sceneReady,spawnLog.c_str());
    }
    static auto nextDisplay=NativeRuntime::Clock::time_point{};
    if(now<nextDisplay){
        for(int feature:{UidDisplay,WideAngle,ShowPaimon,RemoveFog,FastSwitch,RemoveParticles})next[feature]=state(feature);
    }else if(DisplayRuntime::verify(module)){
        nextDisplay=now+std::chrono::milliseconds(100);
        ConfigSearch::Memory memory;
        bool fogBase=DisplayRuntime::updateFog(local[RemoveFog].enabled);
        bool fogExtra=EffectsRuntime::updateFog(memory,local[RemoveFog].enabled);
        bool clouds=EffectsRuntime::updateClouds(memory,local[RemoveFog].enabled);
        bool fog=fogBase&&fogExtra&&clouds;
        next[RemoveFog].available=fog;next[RemoveFog].active=fog&&local[RemoveFog].enabled;
        next[RemoveFog].calls=EffectsRuntime::cloudVisits;
        next[RemoveFog].message=!fog?EffectsRuntime::cloudStatus:local[RemoveFog].enabled?EffectsRuntime::cloudStatus:"Disabled";
        bool particles=EffectsRuntime::updateParticles(memory,local[RemoveParticles].enabled);
        next[RemoveParticles].available=particles;next[RemoveParticles].active=particles&&local[RemoveParticles].enabled;
        next[RemoveParticles].calls=EffectsRuntime::cleared.load();next[RemoveParticles].message=EffectsRuntime::particleStatus;
        bool switching=DisplayRuntime::updateSwitch(local[FastSwitch].enabled);
        next[FastSwitch].available=switching;next[FastSwitch].active=switching&&local[FastSwitch].enabled;
        next[FastSwitch].calls=DisplayRuntime::switchCheckCalls.load()+DisplayRuntime::switchTimeCalls.load();
        next[FastSwitch].message=!switching?"Switch hook unavailable":local[FastSwitch].enabled?"Local checks only; server cooldown still applies":"Disabled";
        if(local[FastSwitch].enabled){
            auto reply=DisplayRuntime::partyReply();
            if(reply.sequence)next[FastSwitch].message+=" | server code "+std::to_string(reply.error);
            if(DisplayRuntime::switchLocalFailures)next[FastSwitch].message+=" | local reason "+std::to_string(DisplayRuntime::switchLastLocalReason.load());
        }
        bool paimon=DisplayRuntime::updatePaimon(memory,local[ShowPaimon].enabled);
        next[ShowPaimon].active=local[ShowPaimon].enabled&&paimon;
        next[ShowPaimon].calls=DisplayRuntime::paimonCalls;
        next[ShowPaimon].message=DisplayRuntime::paimonStatus;
        bool camera=DisplayRuntime::updateCamera(memory,local[WideAngle].enabled,option(local[WideAngle],0,75));
        next[WideAngle].active=local[WideAngle].enabled&&camera;next[WideAngle].available=camera;next[WideAngle].calls=DisplayRuntime::fovCalls;
        next[WideAngle].message=!local[WideAngle].enabled?"Disabled":camera?"FOV applied":"Waiting for main camera / hook";
        auto now=std::chrono::steady_clock::now();
        if(now>=DisplayRuntime::nextUid){
            DisplayRuntime::nextUid=now+std::chrono::milliseconds(250);
            auto& config=local[UidDisplay];auto text=option(config,0)==1?config.text:std::string{};
            bool corner=DisplayRuntime::corner.update(memory,"/BetaWatermarkCanvas(Clone)/Panel/TxtUID",config.enabled,text);
            bool profile=DisplayRuntime::profile.update(memory,"/Canvas/Pages/PlayerProfilePage/GrpProfile/Right/GrpPlayerCard/UID",config.enabled&&option(config,1,1)!=0,text,true);
            next[UidDisplay].active=config.enabled&&(corner||profile);
            next[UidDisplay].message=!config.enabled?"Disabled":corner||profile?"UID display applied":"Waiting for UID text object";
        }else{auto previous=state(UidDisplay);next[UidDisplay].active=previous.active;next[UidDisplay].message=previous.message;}
        next[UidDisplay].calls=DisplayRuntime::corner.calls+DisplayRuntime::profile.calls;
        for(auto entry:{std::pair<int,bool>{UidDisplay,DisplayRuntime::uidSupported},{ShowPaimon,DisplayRuntime::paimonSupported},{RemoveFog,DisplayRuntime::fogSupported},{FastSwitch,DisplayRuntime::switchSupported},{WideAngle,DisplayRuntime::cameraSupported}}){
            if(!entry.second){next[entry.first].active=next[entry.first].available=false;next[entry.first].message="Feature API profile mismatch";}
        }
    }else for(int feature:{UidDisplay,WideAngle,ShowPaimon,RemoveFog,FastSwitch,RemoveParticles}){next[feature].active=next[feature].available=false;next[feature].message="Display API profile mismatch";}
    static std::array<std::string,Count> displayLog;
    for(int feature:{UidDisplay,WideAngle,ShowPaimon,RemoveFog,FastSwitch,RemoveParticles})if(displayLog[feature]!=next[feature].message){
        displayLog[feature]=next[feature].message;
        __android_log_print(ANDROID_LOG_INFO,"ZakoDisplay","feature=%d active=%d available=%d: %s",feature,next[feature].active,next[feature].available,displayLog[feature].c_str());
    }
    {std::lock_guard<std::mutex> lock(mutex);states=std::move(next);}
#else
    (void)module;
#endif
}
}
