#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <iostream>
#include <string>
#include <vector>
#include <filesystem>
#include "entity/Version73Profile.hpp"
#include "entity/EntitySnapshot.hpp"
#define ZAKO_VERSION73_TEST
#define ELFMAG "\177ELF"
#define EM_AARCH64 183
#define PT_NOTE 4
#define NT_GNU_BUILD_ID 3
#define ANDROID_LOG_INFO 4
#define ANDROID_LOG_WARN 5
int __android_log_print(int,const char*,const char*,...){return 0;}
struct Elf64_Ehdr {
    unsigned char e_ident[16];uint16_t e_type,e_machine;uint32_t e_version;
    uint64_t e_entry,e_phoff,e_shoff;uint32_t e_flags;uint16_t e_ehsize,e_phentsize,e_phnum,e_shentsize,e_shnum,e_shstrndx;
};
struct Elf64_Phdr {uint32_t p_type,p_flags;uint64_t p_offset,p_vaddr,p_paddr,p_filesz,p_memsz,p_align;};
static_assert(sizeof(Elf64_Ehdr)==64&&sizeof(Elf64_Phdr)==56);
namespace ConfigSearch {
struct Memory {
    static inline std::map<uintptr_t,std::vector<unsigned char>> blocks;
    static uintptr_t address(uintptr_t p){return p&0x00ffffffffffffffULL;}
    bool read(uintptr_t p,void* output,size_t n){
        p=address(p);if(!n)return true;
        auto it=blocks.upper_bound(p);if(it==blocks.begin())return false;--it;
        auto offset=p-it->first;if(offset>it->second.size()||n>it->second.size()-offset)return false;
        memcpy(output,it->second.data()+offset,n);return true;
    }
    template<class T>T value(uintptr_t p){T result{};read(p,&result,sizeof result);return result;}
    static void bytes(uintptr_t p,const void* in,size_t n){
        auto& block=blocks[p];block.resize(n);memcpy(block.data(),in,n);
    }
    template<class T>static void put(uintptr_t p,T value){bytes(p,&value,sizeof value);}
};
}
namespace SafeHooks {
enum Group {Flight73,Fog73,Combat73,PartySwitch,StoryCamera};
int install(Group,void*,void*,void**){return -1;}
void want(Group,bool){}
}
namespace Version73Test {uintptr_t resolve(unsigned method);}
#include "entity/Version73.cpp"
void managed(uintptr_t,const char*);
namespace Fixture {
using namespace EntityDrawing;
constexpr uintptr_t module=0x10000000,globals=0x40000000,manager=0x50000000;
constexpr uintptr_t actor=0x60000000,other=0x60010000,camera=0x70000000;
constexpr uintptr_t actorTransform=0x61000000,otherTransform=0x61010000,dictionary=0x72000000,entries=0x73000000;
int fovWrites=0;
std::map<std::string,uint32_t> aliases;
std::map<uint32_t,uintptr_t> spawned;
std::vector<Point> createdAt;
std::vector<std::array<uint32_t,4>> interactions;
int combatCalls=0,parameterRemoves=0,destroys=0;
uint32_t campDecode(uint32_t value,void*){return value;}
void campSet(uintptr_t actor,uint32_t value,void*){ConfigSearch::Memory::put(actor+0x47c,value);}
bool parameterPresent=false;float parameterValue=0;
constexpr uintptr_t ability=0x91000000,abilityComponent=0x92000000,attackConfig=0x93000000;
constexpr uintptr_t actionList=0x9d000000,actionArray=0x9d100000,actionObject=0x9d200000,actionComponent=0x9d300000;
uintptr_t configRoot=attackConfig;
uintptr_t createString(void*,const char* value,void*){
    static uintptr_t next=0xa0000000;auto object=next;next+=0x10000;managed(object,"String");
    std::u16string wide;while(*value)wide+=char16_t(static_cast<unsigned char>(*value++));
    ConfigSearch::Memory::put(object+0x10,int(wide.size()));ConfigSearch::Memory::bytes(object+0x14,wide.data(),wide.size()*2);return object;
}
std::string readString(uintptr_t object){ConfigSearch::Memory m;return Version73::stringValue(m,object);}
uint32_t aliasId(uintptr_t,uintptr_t alias,void*){auto it=aliases.find(readString(alias));return it==aliases.end()?0:it->second;}
uintptr_t entityById(uintptr_t,uint32_t id,bool,void*){
    if(id==100)return actor;if(id==200)return other;
    auto it=spawned.find(id);return it==spawned.end()?0:it->second;
}
void createGadget(uintptr_t,uintptr_t alias,uint32_t config,Point at,Point,void*){
    uint32_t id=0xa0100000+uint32_t(createdAt.size()+1);uintptr_t object=0x82000000+uintptr_t(createdAt.size())*0x10000;
    managed(object,"NINDPMPKGBN");ConfigSearch::Memory::put(object+Version73::Profile::EntityRuntime,id);
    ConfigSearch::Memory::put(object+Version73::Profile::EntityConfig,config);
    aliases[readString(alias)]=id;spawned[id]=object;createdAt.push_back(at);
}
void destroy(uintptr_t,uintptr_t alias,bool,void*){auto it=aliases.find(readString(alias));if(it!=aliases.end()){spawned.erase(it->second);aliases.erase(it);++destroys;}}
void interact(uintptr_t,uint32_t id,uint32_t config,int op,int resin,uint32_t,bool,bool,bool,uint32_t,bool,bool,void*){
    interactions.push_back({id,config,uint32_t(op),uint32_t(resin)});
}
uintptr_t abilityOf(uintptr_t,void*){return abilityComponent;}
uintptr_t defaultAbility(uintptr_t,uintptr_t,bool,void*){return ability;}
uintptr_t ownerOf(uintptr_t,void*){return abilityComponent;}
uintptr_t abilityConfig(uintptr_t,void*){return configRoot;}
uintptr_t parameterMap(uintptr_t,void*){return 0x94000000;}
uint32_t parameterHash(uintptr_t,void*){return 123;}
bool dynamicGet(uintptr_t,uint32_t,float* out,void*){*out=parameterValue;return parameterPresent;}
bool parameterSet(uintptr_t,uintptr_t,float value,bool,void*){parameterPresent=true;parameterValue=value;return true;}
bool dynamicRemove(uintptr_t,uint32_t,void*){parameterPresent=false;++parameterRemoves;return true;}
float health(uintptr_t,int property,void*){return property==1010?100:200;}
void submit(uintptr_t,uintptr_t target,uintptr_t config,uintptr_t,Version73::Context64 context,Version73::Nullable32,Point,Point,
            uintptr_t,bool,Version73::Nullable32,uint32_t,bool,uint32_t,Version73::Context80,void*){
    if(target!=other||config!=attackConfig||context.words[0]!=ability||context.words[7]!=1)std::abort();++combatCalls;
    if(context.words[1]!=actionObject||uint32_t(context.words[4])!=0x1234||uint32_t(context.words[4]>>32)!=0x5678)std::abort();
}
uintptr_t player(void*){return actor;}
uintptr_t mainCamera(void*){return camera;}
Point position(uintptr_t object,void*){return object==actorTransform?Point{}:Point{10,0,20};}
int entityType(uintptr_t,void*){return 2;}
Point absolutePosition(void*){return {100,200,300};}
void viewport(uintptr_t,Viewport* out,void*){*out={0,0,1,1};}
void project(uintptr_t,Point* p,bool,Point* out,void*){*out={.5f+p->x*.01f,.5f,1+p->z};}
uintptr_t object(uintptr_t,void*){return 0;}
uintptr_t objectName(uintptr_t,void*){return 0;}
uint32_t pin(uintptr_t,int,void*){static uint32_t next=1;return next++;}
void unpin(uint32_t,void*){}
float fovGet(uintptr_t,void*){return 60;}
void fovSet(uintptr_t,float,void*){++fovWrites;}
}
uintptr_t Version73Test::resolve(unsigned method){
    using namespace Version73::Profile;
    switch(method){
    case Player:return reinterpret_cast<uintptr_t>(Fixture::player);
    case EntityType:return reinterpret_cast<uintptr_t>(Fixture::entityType);
    case AvatarPosition:return reinterpret_cast<uintptr_t>(Fixture::absolutePosition);
    case CreateString:return reinterpret_cast<uintptr_t>(Fixture::createString);
    case AliasId:return reinterpret_cast<uintptr_t>(Fixture::aliasId);
    case EntityById:return reinterpret_cast<uintptr_t>(Fixture::entityById);
    case CreateGadget:return reinterpret_cast<uintptr_t>(Fixture::createGadget);
    case DestroyAlias:return reinterpret_cast<uintptr_t>(Fixture::destroy);
    case Interact:return reinterpret_cast<uintptr_t>(Fixture::interact);
    case AbilityComponent:return reinterpret_cast<uintptr_t>(Fixture::abilityOf);
    case AbilityDefault:return reinterpret_cast<uintptr_t>(Fixture::defaultAbility);
    case AbilityOwner:return reinterpret_cast<uintptr_t>(Fixture::ownerOf);
    case AbilityConfig:return reinterpret_cast<uintptr_t>(Fixture::abilityConfig);
    case ParameterMap:return reinterpret_cast<uintptr_t>(Fixture::parameterMap);
    case ParameterHash:return reinterpret_cast<uintptr_t>(Fixture::parameterHash);
    case DynamicGet:return reinterpret_cast<uintptr_t>(Fixture::dynamicGet);
    case ParameterSet:return reinterpret_cast<uintptr_t>(Fixture::parameterSet);
    case DynamicRemove:return reinterpret_cast<uintptr_t>(Fixture::dynamicRemove);
    case Health:return reinterpret_cast<uintptr_t>(Fixture::health);
    case CombatSubmit:return reinterpret_cast<uintptr_t>(Fixture::submit);
    case CampSet:return reinterpret_cast<uintptr_t>(Fixture::campSet);
    case CampDecode:return reinterpret_cast<uintptr_t>(Fixture::campDecode);
    case MainCamera:return reinterpret_cast<uintptr_t>(Fixture::mainCamera);
    case TransformPosition:return reinterpret_cast<uintptr_t>(Fixture::position);
    case Viewport:return reinterpret_cast<uintptr_t>(Fixture::viewport);
    case Project:return reinterpret_cast<uintptr_t>(Fixture::project);
    case ComponentObject:return reinterpret_cast<uintptr_t>(Fixture::object);
    case ObjectName:return reinterpret_cast<uintptr_t>(Fixture::objectName);
    case Pin:return reinterpret_cast<uintptr_t>(Fixture::pin);
    case Unpin:return reinterpret_cast<uintptr_t>(Fixture::unpin);
    case FovGet:return reinterpret_cast<uintptr_t>(Fixture::fovGet);
    case FovSet:return reinterpret_cast<uintptr_t>(Fixture::fovSet);
    default:std::cerr<<"Unexpected native call "<<method<<'\n';std::abort();
    }
}
void check(bool condition,const char* text){if(!condition){std::fprintf(stderr,"FAIL %s\n",text);std::exit(1);}}
void managed(uintptr_t object,const char* name){
    using M=ConfigSearch::Memory;
    M::put(object,object+0x1000);M::put(object+0x1078,object+0x2000);
    M::put(object+0x1050,uintptr_t(0xc42f));
    std::array<char,128> chars{};std::strncpy(chars.data(),name,127);M::bytes(object+0x2000,chars.data(),chars.size());
    M::put(object+0x10,object+0x3000);
}
int main(){
    using M=ConfigSearch::Memory;
    using namespace Fixture;
    using namespace Version73;
    Elf64_Ehdr header{};memcpy(header.e_ident,ELFMAG,4);header.e_machine=EM_AARCH64;header.e_phoff=64;header.e_phnum=1;header.e_phentsize=56;
    M::put(module,header);
    Elf64_Phdr ph{};ph.p_type=PT_NOTE;ph.p_vaddr=0x1000;ph.p_memsz=36;M::put(module+64,ph);
    std::array<unsigned char,36> note{};uint32_t fields[]={4,20,NT_GNU_BUILD_ID};memcpy(note.data(),fields,12);memcpy(note.data()+12,"GNU",4);
    M::bytes(module+0x1000,note.data(),note.size());
    check(!supported(module),"foreign build must not be accepted");
    for(size_t i=0;i<20;i++)note[16+i]=std::stoi(std::string(Profile::buildId+i*2,2),nullptr,16);
    M::bytes(module+0x1000,note.data(),note.size());
    check(supported(module),"7.3 Build ID accepted");
    for(auto& entry:Profile::entries)M::bytes(module+entry.rva,entry.words,sizeof entry.words);
    M::bytes(module+Profile::dictionaryLayout.rva,Profile::dictionaryLayout.words,sizeof Profile::dictionaryLayout.words);
    uint32_t mismatch=0;M::put(module+Profile::entries[Profile::FovSet].rva,mismatch);
    check(prepare(module),"unrelated FOV mismatch does not disable the scene reader");
    M::put(module+Profile::globals,Fixture::globals);M::put(Fixture::globals+Profile::world,manager);
    managed(manager,"IGCKGGHDHKB");managed(actor,"ABNINHDJNFG");managed(other,"PFFMKHBGKEA");
    M classMemory;
    check(Version73::name(classMemory,manager)=="IGCKGGHDHKB"&&classMemory.value<uintptr_t>(manager+0x1050)==0xc42f,
          "7.3 class name uses the observed +0x78 field and ignores the non-pointer legacy +0x50 slot");
    managed(camera,"Camera");managed(actorTransform,"Transform");managed(otherTransform,"Transform");
    M::put(actor+Profile::EntityRuntime,uint32_t(100));M::put(other+Profile::EntityRuntime,uint32_t(200));
    M::put(actor+Profile::EntityConfig,uint32_t(10000007));M::put(other+Profile::EntityConfig,uint32_t(21010101));
    M::put(actor+Profile::EntityTransform,actorTransform);M::put(other+Profile::EntityTransform,otherTransform);
    M::put(manager+Profile::EntityDictionary,dictionary);M::put(dictionary+0x10,entries);
    M::put(dictionary+0x18,uintptr_t(0x74000000));
    M::put(dictionary+0x20,int(2));M::put(dictionary+0x24,int(1));M::put(entries+0x18,uint64_t(2));
    for(auto item:{std::pair<uintptr_t,uint32_t>{actor,100},{other,200}}){
        auto at=entries+0x20+(item.first==actor?0:24);
        std::array<unsigned char,24> bytes{};memcpy(bytes.data()+8,&item.second,4);memcpy(bytes.data()+16,&item.first,8);
        M::bytes(at,bytes.data(),bytes.size());
    }
    auto output=sample(module,true,false,200);
    check(output.ready&&output.entities.size()==1&&output.characters==1&&output.others==1,"7.3 dictionary draws the non-player entity and counts both");
    check(output.entities[0].config==21010101&&output.entities[0].runtime==200&&std::abs(output.entities[0].screen.x-.6f)<.0001f,"new offsets and Unity projection are used");
    check(sample(module,true,false,5).entities.empty(),"draw distance still filters objects");
    check(sample(module,false,false,200).ready&&sample(module,false,false,200).entities.empty(),"disabled drawing keeps a valid snapshot without labels");
    M::put(entries+0x18,uint64_t(999999));
    check(!sample(module,true,false,200).ready,"invalid collection count is rejected");
    GameFeatures::Config config;config.enabled=true;
    M memory;
    auto result=Version73::fov(memory,config);
    check(!result.available&&fovWrites==0,"unverified native FOV entry is never called");
    std::array<GameFeatures::Config,GameFeatures::Count> configs;
    std::array<GameFeatures::State,GameFeatures::Count> states;
    configs[GameFeatures::Aura1].enabled=true;configs[GameFeatures::Spawn].enabled=true;
    features(module,configs,states);
    check(!states[GameFeatures::Aura1].active&&!states[GameFeatures::Aura1].available&&
          !states[GameFeatures::Spawn].active&&states[GameFeatures::Spawn].available,
          "unavailable combat hook and missing ActorManager never call legacy native entries");
    std::array<uintptr_t,2048> managers{};managers[0xb00/8]=0x85000000;managers[0xc00/8]=0x86000000;
    M::bytes(Fixture::globals+0x9000,managers.data(),sizeof managers);
    M::put(Fixture::globals+0x9b00,uintptr_t(0x85000000));
    M::put(Fixture::globals+0x9c00,uintptr_t(0x86000000));
    managed(0x85000000,"ActorManager");managed(0x86000000,"GHNGCJANHNG");
    auto& spawnConfig=configs[GameFeatures::Spawn];spawnConfig.text="73046005";
    auto spawnState=Version73::spawn73(memory,manager,actor,spawnConfig,{{GameFeatures::Spawn,GameFeatures::Generate},{GameFeatures::Spawn,GameFeatures::Generate}},{});
    check(createdAt.size()==2&&aliases.size()==2,"repeated generation creates independent unique aliases");
    Version73::spawn73(memory,manager,actor,spawnConfig,{},{});
    check(Version73::spawning.confirmed==2,"spawn confirmation requires entity ID and config readback");
    check(createdAt[0].x==100&&createdAt[0].z==303,"spawn uses absolute avatar position and configured offset");
    spawnConfig.enabled=false;
    Version73::spawn73(memory,manager,actor,spawnConfig,{{GameFeatures::Spawn,GameFeatures::Clear}},{});
    check(destroys==2&&spawned.empty(),"clear destroys only tracked aliases with matching live identities");
    spawnConfig.enabled=true;
    auto layoutPath=std::filesystem::temp_directory_path()/"zako73-layout-fixture.json";
    {std::ofstream file(layoutPath);file<<R"({"configid":73046005,"entities":[{"x":1,"y":2,"z":3},{"x":-1,"y":0,"z":4}]})";}
    spawnConfig.layoutFile=layoutPath.string();size_t beforeLayout=createdAt.size();
    Version73::spawn73(memory,manager,actor,spawnConfig,{{GameFeatures::Spawn,GameFeatures::LoadLayout}},{});
    std::filesystem::remove(layoutPath);
    check(createdAt.size()==beforeLayout+2&&createdAt.back().x==99&&createdAt.back().z==307,"layout action loads all points with the same placement transform");
    configs[GameFeatures::AutoPickup].enabled=true;
    std::vector<Version73::LiveEntity> items{{other,200,21010101,22,{},1}};
    Version73::collect73(memory,manager,items,configs,states);
    check(interactions.size()==1&&interactions.back()==std::array<uint32_t,4>{200,21010101,0,1},"pickup sends current live identity with finish operation and normal resin mode");
    Version73::collecting.next=0;Version73::collect73(memory,manager,items,configs,states);
    check(interactions.size()==1,"pickup retry throttling avoids a per-frame request flood");
    Version73::collecting.next=0;Version73::collecting.retries.clear();items[0].runtime=201;
    Version73::collect73(memory,manager,items,configs,states);
    check(interactions.size()==1,"stale pickup identity is rejected before native dispatch");
    Version73::valid[Profile::Interact]=false;
    Version73::collect73(memory,manager,items,configs,states);
    check(!states[GameFeatures::AutoPickup].available&&interactions.size()==1,"interaction signature failure is isolated from other feature interfaces");
    Version73::valid[Profile::Interact]=true;
    managed(abilityComponent,"MCPCFNFMFEN");M::put(abilityComponent+0x28,other);M::put(abilityComponent+0x188,uintptr_t(0x96000000));
    managed(ability,"CCDOKJKFLLG");managed(attackConfig,"MLIEAOAODEJ");M::put(attackConfig+0x40,createString(nullptr,"CrashDamage",nullptr));
    managed(actionObject,"JPDCFDIKOCK");M::put(actionObject+0x80,ability);M::put(actionObject+0x78,actionComponent);M::put(actionObject+0xF0,uint32_t(0x1234));
    managed(actionComponent,"MCPCFNFMFEN");M::put(actionComponent+0x14,uint32_t(0x5678));
    M::put(ability+0x68,actionList);M::put(actionList+0x10,actionArray);M::put(actionList+0x18,int(1));
    M::put(actionArray+0x18,uint64_t(1));M::put(actionArray+0x20,actionObject);
    managed(0x97000000,"JKLDMBJGAPI");M::put(other+0xf0,uintptr_t(0x97000000));M::put(0x97000088,other);
    M::put(0x97000058,uintptr_t(0x98000000));M::put(0x98000018,uint64_t(1));M::put(0x98000020,uintptr_t(0x99000000));
    managed(0x99000000,"EPDPFAFECAB");M::put(0x99000028,other);
    Version73::LiveEntity target{other,200,21010101,2,{},5};
    check(Version73::submit73(memory,manager,target,1234,1)&&combatCalls==1&&parameterValue==1234,"combat adapter validates ownership and dynamic damage readback before dispatch");
    Version73::restoreDamage73(memory,manager);
    check(!parameterPresent&&parameterRemoves==1,"disabling aura removes a parameter that was originally absent");
    parameterPresent=true;parameterValue=7;
    check(Version73::submit73(memory,manager,target,55,2),"second damage submission succeeds");
    Version73::restoreDamage73(memory,manager);
    check(parameterPresent&&parameterValue==7,"disabling aura restores a pre-existing damage parameter");
    for(auto kind:{"HMNOCKAMHPG","HNCHFLBJEDH","KBMMKBHFFNL"}){
        managed(abilityComponent,kind);
        check(Version73::submit73(memory,manager,target,88,1),"7.3 derived ability components remain valid combat owners");
        Version73::restoreDamage73(memory,manager);
        check(parameterPresent&&parameterValue==7,"derived component parameter restoration retains the original value");
    }
    Version73::DamageStage73 failure=Version73::DamageStage73::Submitted;
    int beforeRejected=combatCalls;
    M::put(abilityComponent+0x28,actor);
    check(!Version73::submit73(memory,manager,target,99,1,&failure)&&failure==Version73::DamageStage73::Component&&combatCalls==beforeRejected,
        "accepting derived components still rejects a foreign entity owner before dispatch");
    M::put(abilityComponent+0x28,other);
    managed(abilityComponent,"UnrelatedComponent");
    check(!Version73::submit73(memory,manager,target,99,1,&failure)&&failure==Version73::DamageStage73::Component,
        "unknown component classes cannot reach native ability lookup");
    managed(abilityComponent,"KBMMKBHFFNL");
    configRoot=0x9b000000;managed(configRoot,"FIOPLDNFIAI");
    M::put(configRoot+0x18,uintptr_t(0x9c000000));
    M::put(0x9c000018,uint64_t(1));M::put(0x9c000020,attackConfig);
    check(Version73::submit73(memory,manager,target,91,1,&failure)&&failure==Version73::DamageStage73::Submitted,
        "derived component resolves CrashDamage through the Default configuration action array");
    Version73::restoreDamage73(memory,manager);
    M::put(0x9c000018,uint64_t(0));
    check(!Version73::submit73(memory,manager,target,99,1,&failure)&&failure==Version73::DamageStage73::Config,
        "missing damage configuration reports its stage without claiming a successful hit");
    configRoot=attackConfig;
    M::put(ability+0x68,uintptr_t(0));
    check(!Version73::submit73(memory,manager,target,99,1,&failure)&&failure==Version73::DamageStage73::Action,
        "missing damage action reports its stage without dispatching");
    M::put(ability+0x68,actionList);
    GameFeatures::Config campConfig;campConfig.enabled=true;M::put(actor+0x47c,uint32_t(3));
    check(Version73::camp73(memory,actor,campConfig).active&&memory.value<uint32_t>(actor+0x47c)==4001,"camp applies through the native setter");
    campConfig.enabled=false;Version73::camp73(memory,actor,campConfig);
    check(memory.value<uint32_t>(actor+0x47c)==3,"camp restores the original value when disabled");
    std::cout<<"PASS 7.3 build/API gates, scene reader, repeat/layout generation, owned cleanup, pickup throttling, combat submission and parameter/camp restoration\n";
}
