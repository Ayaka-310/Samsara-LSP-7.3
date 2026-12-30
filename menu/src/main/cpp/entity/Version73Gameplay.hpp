#pragma once

#include <sys/uio.h>
#include <unistd.h>
#include <sys/types.h>
uintptr_t singleton(M& m,const char* wanted){
    struct Slot {uintptr_t root=0,offset=0;double retry=0;};
    static std::unordered_map<std::string,Slot> slots;
    auto root=globals(m);auto& slot=slots[wanted];
    if(root!=slot.root)slot={root,0,0};
    if(slot.offset){auto object=pointer(m,root+slot.offset);if(name(m,object)==wanted)return object;slot.offset=0;}
    if(!root||now()<slot.retry)return 0;
    slot.retry=now()+1;
    std::array<uintptr_t,2048> values{};
    if(!m.read(root+0x9000,values.data(),sizeof values))return 0;
    for(size_t i=0;i<values.size();i++){
        auto object=M::address(values[i]);
        if(object>=65536&&!(object&7)&&name(m,object)==wanted){slot.offset=0x9000+i*8;return object;}
    }
    return 0;
}

struct LiveEntity {uintptr_t object=0;uint32_t runtime=0,config=0;int kind=0;Point at{};float distance=0;};
bool entities(M& m,uintptr_t manager,uintptr_t actor,std::vector<LiveEntity>& out){
    if(!has({Profile::EntityType}))return false;
    auto dictionary=pointer(m,manager+Profile::EntityDictionary),array=pointer(m,dictionary+Profile::dictionaryEntries);
    uint64_t count=m.value<uint64_t>(array+0x18);
    Point origin;if(!array||count>65536||!position(m,actor,origin))return false;
    for(size_t i=0;i<count;i++){
        auto entry=array+0x20+i*24;if(m.value<int>(entry)<0)continue;
        auto object=pointer(m,entry+16);auto runtime=m.value<uint32_t>(object+Profile::EntityRuntime);
        if(!object||object==actor||!runtime||runtime!=m.value<uint32_t>(entry+8))continue;
        LiveEntity item;item.object=object;item.runtime=runtime;item.config=m.value<uint32_t>(object+Profile::EntityConfig);
        item.kind=fn<int(*)(uintptr_t,void*)>(Profile::EntityType)(object,nullptr);
        if((item.kind!=2&&item.kind!=22&&item.kind!=26&&!(item.kind>=13&&item.kind<=16)&&item.kind!=40&&item.kind!=41)||!item.config||!position(m,object,item.at))continue;
        item.distance=std::hypot(std::hypot(item.at.x-origin.x,item.at.y-origin.y),item.at.z-origin.z);
        if(std::isfinite(item.distance))out.push_back(item);
    }
    return pointer(m,dictionary+Profile::dictionaryEntries)==array&&world(m)==manager;
}
uintptr_t entityById(M& m,uintptr_t manager,uint32_t id){
    if(!manager||!id||!has({Profile::EntityById}))return 0;
    auto object=fn<uintptr_t(*)(uintptr_t,uint32_t,bool,void*)>(Profile::EntityById)(manager,id,true,nullptr);
    return m.value<uint32_t>(object+Profile::EntityRuntime)==id?object:0;
}
bool identity(M& m,uintptr_t manager,const LiveEntity& item){
    return entityById(m,manager,item.runtime)==item.object&&m.value<uint32_t>(item.object+Profile::EntityConfig)==item.config;
}

struct Collect73 {uint64_t calls=0;double next=0;uintptr_t world=0;std::unordered_map<uint32_t,double> retries;LiveEntity chest;double finish=0;};
Collect73 collecting;
void collect73(M& m,uintptr_t manager,const std::vector<LiveEntity>& items,const std::array<Config,Count>& config,std::array<State,Count>& states){
    bool usable=has({Profile::Interact,Profile::EntityById,Profile::EntityType});
    if(collecting.world!=manager){collecting={};collecting.world=manager;}
    bool wanted=config[AutoPickup].enabled||config[AutoChest].enabled;
    auto sender=wanted&&usable?singleton(m,"GHNGCJANHNG"):0;
    using Submit=void(*)(uintptr_t,uint32_t,uint32_t,int,int,uint32_t,bool,bool,bool,uint32_t,bool,bool,void*);
    auto send=[&](const LiveEntity& item,int op){
        if(!sender||!identity(m,manager,item))return false;
        fn<Submit>(Profile::Interact)(sender,item.runtime,item.config,op,1,0,false,false,false,0,false,false,nullptr);
        ++collecting.calls;return true;
    };
    if(!config[AutoChest].enabled)collecting.chest={};
    if(sender&&collecting.chest.object&&now()>=collecting.finish){send(collecting.chest,0);collecting.chest={};}
    if(sender&&now()>=collecting.next&&!collecting.chest.object){
        collecting.next=now()+.15;
        const LiveEntity* nearest=nullptr;
        for(auto& item:items){
            bool candidate=(config[AutoPickup].enabled&&item.kind==22)||(config[AutoChest].enabled&&item.kind==26);
            if(!candidate||item.distance>3||collecting.retries[item.runtime]>now())continue;
            if(!nearest||item.distance<nearest->distance)nearest=&item;
        }
        if(nearest){
            collecting.retries[nearest->runtime]=now()+3;
            if(send(*nearest,nearest->kind==26?1:0)&&nearest->kind==26){collecting.chest=*nearest;collecting.finish=now()+.065;}
        }
        for(auto it=collecting.retries.begin();it!=collecting.retries.end();)if(it->second<now())it=collecting.retries.erase(it);else ++it;
    }
    for(int i:{AutoChest,AutoPickup})states[i]={usable,config[i].enabled&&sender,collecting.calls,
        !config[i].enabled?"Disabled":!usable?"7.3 interaction API mismatch":!sender?"Waiting for interaction sender":"7.3 nearby interaction requests; inventory receipt not confirmed"};
}

struct Spawn73 {
    struct Owned {std::string alias;uint32_t id=0,config=0;double at=0;bool notified=false,timedOut=false;};
    uintptr_t world=0;uint64_t sequence=0,confirmed=0;
    std::vector<Owned> owned;size_t service=0;
    std::deque<std::pair<int,double>> commands;
    SpawnLayout::Layout layout;size_t cursor=0;int layoutKind=0;bool batch=false;
    PositionEditor::Placement placement;
    double nextLoop=0;std::string message="Ready",selected;
};
Spawn73 spawning;
bool load73(const std::string& path,SpawnLayout::Layout& layout){
    std::ifstream file(path,std::ios::binary);if(!file)return false;
    std::string bytes((std::istreambuf_iterator<char>(file)),{});
    return SpawnLayout::parse(bytes,layout);
}
bool configId73(const std::string& text,uint32_t& id){
    uint64_t parsed=0;if(text.empty()||text.size()>10)return false;
    for(unsigned char c:text){if(c<'0'||c>'9')return false;parsed=parsed*10+c-'0';if(parsed>UINT32_MAX)return false;}
    id=uint32_t(parsed);return id!=0;
}
bool create73(M& m,uintptr_t manager,uintptr_t actors,uint32_t config,int kind,Point at,float yaw){
    if(!config||!finite(at)||world(m)!=manager)return false;
    auto alias="__zako73_"+std::to_string(uint64_t(now()*1000000))+"_"+std::to_string(++spawning.sequence);
    auto managed=text(alias);if(name(m,managed)!="String")return false;
    auto lookup=fn<uint32_t(*)(uintptr_t,uintptr_t,void*)>(Profile::AliasId);
    if(lookup(actors,managed,nullptr))return false;
    if(kind==1){
        using Create=void(*)(uintptr_t,uintptr_t,uint32_t,uint32_t,Point,float,uint32_t,float,bool,uintptr_t,void*);
        fn<Create>(Profile::CreateMonster)(actors,managed,config,0,at,yaw,0,1,false,0,nullptr);
    }else fn<void(*)(uintptr_t,uintptr_t,uint32_t,Point,Point,void*)>(Profile::CreateGadget)(actors,managed,config,at,{0,yaw,0},nullptr);
    spawning.owned.push_back({std::move(alias),0,config,now()});
    spawning.message="7.3 creation submitted; waiting for entity readback";return true;
}
State spawn73(M& m,uintptr_t manager,uintptr_t actor,const Config& c,const std::deque<std::pair<int,int>>& commands,const std::string& builtin){
    bool api=has({Profile::CreateGadget,Profile::CreateMonster,Profile::AliasId,Profile::DestroyAlias,Profile::EntityById,Profile::CreateString,Profile::AvatarPosition});
    if(spawning.world!=manager){spawning.owned.clear();spawning.commands.clear();spawning.batch=false;spawning.world=manager;PositionEditor::reset();}
    PositionEditor::Transform transform{{option(c,1),option(c,2),option(c,3,3)},option(c,4),option(c,8,1)};
    PositionEditor::configure(c.enabled&&option(c,7)!=0,transform);
    if(spawning.selected!=c.layoutFile&&!c.layoutFile.empty()){
        SpawnLayout::Layout loaded;if(load73(c.layoutFile,loaded)){PositionEditor::select(loaded,c.layoutFile);spawning.selected=c.layoutFile;}
        else spawning.message="Layout file invalid or unavailable";
    }
    for(auto [feature,action]:commands)if(feature==Spawn&&validAction(feature,action))spawning.commands.emplace_back(action,now());
    if(!c.enabled){
        spawning.batch=false;
        spawning.commands.erase(std::remove_if(spawning.commands.begin(),spawning.commands.end(),[](auto command){
            return command.first!=Clear&&command.first!=StopLayout&&command.first!=EditorReset&&command.first!=EditorBuiltin;
        }),spawning.commands.end());
    }
    auto actors=pointer(m,globals(m)+Profile::actorManager);
    bool scene=actor&&manager&&name(m,actors)=="ActorManager";
    if(api&&scene){
        auto lookup=fn<uint32_t(*)(uintptr_t,uintptr_t,void*)>(Profile::AliasId);
        size_t budget=std::min(size_t(32),spawning.owned.size());
        while(budget--){
            if(spawning.service>=spawning.owned.size())spawning.service=0;
            auto it=spawning.owned.begin()+spawning.service++;
            if(it->id)continue;
            auto id=lookup(actors,text(it->alias),nullptr);auto object=entityById(m,manager,id);
            if(id&&((id>>27)&0xfffeu)==0x14u&&(id&0x100000u)&&object&&m.value<uint32_t>(object+Profile::EntityConfig)==it->config){
                it->id=id;++spawning.confirmed;spawning.message="7.3 local entity confirmed";
                if(name(m,object)=="NINDPMPKGBN"&&has({Profile::SkillCreate})){
                    auto network=singleton(m,"KDPHPMDPFJD"),sender=singleton(m,"GHNGCJANHNG");
                    if(network&&sender&&!it->notified&&world(m)==manager){
                        it->notified=true;fn<void(*)(uintptr_t,uintptr_t,void*)>(Profile::SkillCreate)(network,object,nullptr);
                        spawning.message="7.3 entity confirmed; native creation notification submitted (teammate visibility unverified)";
                    }
                }
            }
            else if(!it->timedOut&&now()-it->at>5){it->timedOut=true;spawning.message="Creation not confirmed; alias retained for later readback / cleanup";}
        }
    }
    if((c.enabled||!spawning.commands.empty())&&api&&scene){
        auto absolute=fn<Point(*)(void*)>(Profile::AvatarPosition)(nullptr);
        auto at=[&]{return Point{absolute.x+transform.offset.x,absolute.y+transform.offset.y,absolute.z+transform.offset.z};};
        auto begin=[&](const std::string& path,int kind){
            SpawnLayout::Layout layout;
            if(!load73(path,layout)){spawning.message="Layout file invalid or unavailable";return;}
            spawning.placement=PositionEditor::placement();
            if(spawning.placement.enabled){
                auto frame=PositionEditor::snapshot();
                if(!frame.ready||now()-frame.time>.5||!PositionEditor::matches(frame.placement,manager,0)){spawning.message="Position editor is waiting for a fresh scene preview";return;}
                spawning.placement=frame.placement;
            }else{spawning.placement={};spawning.placement.origin={absolute.x,absolute.y,absolute.z};spawning.placement.transform=transform;}
            spawning.layout=std::move(layout);spawning.cursor=0;spawning.layoutKind=kind;spawning.batch=true;PositionEditor::select(spawning.layout,path);
        };
        while(!spawning.commands.empty()){
            auto [action,atTime]=spawning.commands.front();spawning.commands.pop_front();
            if(now()-atTime>5){spawning.message="Scene was unavailable; command expired";continue;}
            if(action==EditorReset)PositionEditor::reset();
            else if(action==EditorBuiltin)PositionEditor::selectBuiltin();
            else if(action==StopLayout||action==Stop){spawning.batch=false;spawning.nextLoop=now()+1;}
            else if(action==Clear){
                spawning.batch=false;
                std::vector<Spawn73::Owned> remaining;
                for(auto& owned:spawning.owned){
                    auto alias=text(owned.alias);auto id=fn<uint32_t(*)(uintptr_t,uintptr_t,void*)>(Profile::AliasId)(actors,alias,nullptr);
                    auto object=entityById(m,manager,id);
                    if((!owned.id||id==owned.id)&&((id>>27)&0xfffeu)==0x14u&&(id&0x100000u)&&object&&m.value<uint32_t>(object+Profile::EntityConfig)==owned.config)
                        fn<void(*)(uintptr_t,uintptr_t,bool,void*)>(Profile::DestroyAlias)(actors,alias,false,nullptr);
                    if(fn<uint32_t(*)(uintptr_t,uintptr_t,void*)>(Profile::AliasId)(actors,alias,nullptr))remaining.push_back(owned);
                }
                spawning.owned=std::move(remaining);spawning.message=spawning.owned.empty()?"Owned aliases cleared":"Cleanup submitted; pending aliases retained";
            }else if(action==Generate){uint32_t id=0;if(configId73(c.text,id))create73(m,manager,actors,id,int(option(c,0)),at(),transform.yaw);else spawning.message="Config ID must be a nonzero uint32";}
            else if(action==BuiltinLayout)begin(builtin,0);
            else if(action==LoadLayout)begin(c.layoutFile,int(option(c,0)));
            else if(action==EditorGenerate)begin(PositionEditor::path(),0);
        }
        auto until=now()+.006;
        while(spawning.batch&&spawning.cursor<spawning.layout.points.size()&&now()<until){
            auto p=PositionEditor::place(spawning.layout.points[spawning.cursor++],spawning.placement);
            if(!create73(m,manager,actors,spawning.layout.id,spawning.layoutKind,{p.x,p.y,p.z},transform.yaw)){spawning.batch=false;spawning.message="Scene or layout coordinate invalid; generation stopped";}
        }
        if(spawning.cursor==spawning.layout.points.size())spawning.batch=false;
        if(c.enabled&&option(c,5)!=0&&!spawning.batch&&now()>=spawning.nextLoop){
            spawning.nextLoop=now()+1/std::clamp(option(c,6,1),.2f,10.f);
            uint32_t id=0;if(configId73(c.text,id))create73(m,manager,actors,id,int(option(c,0)),at(),transform.yaw);
        }
    }
    return {api,c.enabled&&scene,spawning.confirmed,!c.enabled?"Disabled":!api?"7.3 creation API mismatch":!scene?"Waiting for scene / ActorManager":spawning.message};
}

uintptr_t damageConfig73(M& m,uintptr_t root){
    std::vector<uintptr_t> nodes{root};std::unordered_set<uintptr_t> seen;
    for(size_t i=0;i<nodes.size()&&i<2048;i++){
        auto object=nodes[i];if(!object||!seen.insert(object).second)continue;
        auto kind=name(m,object);
        if(kind=="MLIEAOAODEJ"){
            for(size_t offset:{0x40,0x58,0x60})if(stringValue(m,pointer(m,object+offset))=="CrashDamage")return object;
            continue;
        }
        auto route=std::lower_bound(std::begin(Profile::routeClasses),std::end(Profile::routeClasses),kind,[](auto& a,const std::string& b){return a.name<b;});
        if(route==std::end(Profile::routeClasses)||kind!=route->name)continue;
        for(unsigned j=0;j<route->count;j++){
            auto field=Profile::routeFields[route->start+j];auto child=pointer(m,object+field.offset);if(!child)continue;
            if(!field.kind){nodes.push_back(child);continue;}
            auto array=field.kind==1?child:pointer(m,child+0x10);uint64_t count=m.value<uint64_t>(array+0x18);
            if(!array||count>4096)continue;
            if(field.kind==2){int used=m.value<int>(child+0x18);if(used<0||uint64_t(used)>count)continue;count=used;}
            for(size_t n=0;n<count&&nodes.size()<8192;n++){
                auto at=array+0x20+n*(field.kind==3?24:8);
                if(field.kind==3&&m.value<int>(at)<0)continue;
                nodes.push_back(pointer(m,at+(field.kind==3?16:0)));
            }
        }
    }
    return 0;
}

void story73(M& m,const Config& config,State& state){
    static uint64_t calls=0;static double next=0;
    bool api=has({Profile::QuickSkip,Profile::TalkSkip,Profile::InteractionLoading});
    if(!config.enabled){state={api,false,calls,"Disabled"};return;}
    auto manager=api?singleton(m,"InteractionManager"):0;
    if(manager&&now()>=next){
        next=now()+.3;
        if(!fn<bool(*)(uintptr_t,void*)>(Profile::InteractionLoading)(manager,nullptr)){
            if(fn<bool(*)(uintptr_t,void*)>(Profile::QuickSkip)(manager,nullptr))++calls;
            else if(option(config,0)!=0)fn<void(*)(uintptr_t,void*)>(Profile::TalkSkip)(manager,nullptr);
        }
    }
    state={api,manager!=0,calls,!api?"7.3 dialogue API mismatch":!manager?"Waiting for InteractionManager":"7.3 dialogue skip requests"};
}

struct Context64 {uint64_t words[8]{};};
struct Context80 {uint64_t words[10]{};};
struct Nullable32 {uint32_t value=0,present=0;};
using Factory73=uintptr_t(*)(uintptr_t,uintptr_t,uintptr_t,uintptr_t,Context64,Nullable32,Point,Point,uint32_t,uintptr_t,Nullable32,uint32_t,Context80,void*);
Factory73 originalFactory73=nullptr;
std::atomic<bool> elementEnabled73{false};
std::atomic<uintptr_t> elementActor73{0};
std::atomic<int> elementChoice73{0};
std::atomic<bool> randomElement73{false};
std::atomic<uint64_t> elementCalls73{0};
thread_local int auraElement73=-1;
thread_local uintptr_t auraSource73=0;
uintptr_t factory73(uintptr_t source,uintptr_t target,uintptr_t cfg,uintptr_t key,Context64 context,Nullable32 extra,Point at,Point direction,
                    uint32_t attack,uintptr_t collider,Nullable32 kind,uint32_t unknown,Context80 extra2,void* method){
    auto result=originalFactory73(source,target,cfg,key,context,extra,at,direction,attack,collider,kind,unknown,extra2,method);
    if(!result)return result;
    int element=-1;
    if(auraElement73>=0&&source==auraSource73)element=auraElement73;
    else if(elementEnabled73.load()&&source==elementActor73.load()){
        element=elementChoice73.load();
        if(randomElement73.load()){static thread_local unsigned sequence=0;element=AuraOptions::elements[++sequence%8];}
    }
    if(element>=0&&AuraOptions::validElement(element)){
        fn<void(*)(uintptr_t,int,void*)>(Profile::AttackElementSet)(result,element,nullptr);++elementCalls73;
    }
    return result;
}
bool combatHook73(bool wanted){
    if(!wanted){elementEnabled73=false;SafeHooks::want(SafeHooks::Combat73,false);return true;}
    if(!has({Profile::AttackFactory,Profile::AttackElementSet}))return false;
    if(!originalFactory73&&SafeHooks::install(SafeHooks::Combat73,reinterpret_cast<void*>(base+Profile::entries[Profile::AttackFactory].rva),
        reinterpret_cast<void*>(factory73),reinterpret_cast<void**>(&originalFactory73)))return false;
    SafeHooks::want(SafeHooks::Combat73,true);return true;
}
uintptr_t combat73(M& m,uintptr_t entity){
    auto holder=pointer(m,entity+0xf0);
    if(name(m,holder)!="JKLDMBJGAPI"||pointer(m,holder+0x88)!=entity)return 0;
    auto array=pointer(m,holder+0x58);uint64_t count=m.value<uint64_t>(array+0x18);
    if(!array||count>256)return 0;
    for(size_t i=0;i<count;i++){
        auto component=pointer(m,array+0x20+i*8);auto kind=name(m,component);
        if((kind=="DLDNGLAGPCG"||kind=="EPDPFAFECAB"||kind=="FDAMFPKJGNE"||kind=="EGGBBBNCCCA"||kind=="LHJNPCAPKNA"||kind=="KFDCDMFGGCB"||kind=="FDBJEGCMHEH"||kind=="PDDGLINHDEO"||kind=="BFCPIDINNEL"||kind=="AHAEBIKAMKP")&&pointer(m,component+0x28)==entity)return component;
    }
    return 0;
}
struct DamageRecord73 {LiveEntity entity;uintptr_t ability=0,config=0;bool present=false;float before=0,last=0;};
std::unordered_map<uintptr_t,DamageRecord73> damage73;
enum class DamageStage73 {Submitted,Identity,Combat,Health,Component,Ability,Config,Parameter,Action,Position,EventType,EventCreate,EventTarget,EventManager,EventDispatch};
const char* damageStage73(DamageStage73 stage){
    switch(stage){
        case DamageStage73::Submitted:return "native submit returned; damage unconfirmed";
        case DamageStage73::Identity:return "target identity changed";
        case DamageStage73::Combat:return "combat component unavailable";
        case DamageStage73::Health:return "target health unavailable / depleted";
        case DamageStage73::Component:return "ability component unavailable / owner mismatch";
        case DamageStage73::Ability:return "Default ability unavailable / owner mismatch";
        case DamageStage73::Config:return "CrashDamage configuration not found";
        case DamageStage73::Parameter:return "damage parameter readback failed";
        case DamageStage73::Action:return "damage action unavailable / owner mismatch";
        case DamageStage73::Position:return "target position unavailable";
        case DamageStage73::EventType:return "collision event type unavailable";
        case DamageStage73::EventCreate:return "collision event creation failed";
        case DamageStage73::EventTarget:return "collision event target failed";
        case DamageStage73::EventManager:return "event manager unavailable";
        case DamageStage73::EventDispatch:return "collision event dispatch failed";
    }
    return "unknown combat stage";
}
uintptr_t defaultAbility73(M& m,uintptr_t entity,DamageStage73* stage=nullptr){
    auto component=fn<uintptr_t(*)(uintptr_t,void*)>(Profile::AbilityComponent)(entity,nullptr);
    auto kind=name(m,component);
    if(stage)*stage=DamageStage73::Component;
    if((kind!="MCPCFNFMFEN"&&kind!="HMNOCKAMHPG"&&kind!="HNCHFLBJEDH"&&kind!="KBMMKBHFFNL")||
        pointer(m,component+0x28)!=entity||!pointer(m,component+0x188))return 0;
    if(stage)*stage=DamageStage73::Ability;
    auto ability=fn<uintptr_t(*)(uintptr_t,uintptr_t,bool,void*)>(Profile::AbilityDefault)(component,text("Default"),false,nullptr);
    if(name(m,ability)!="CCDOKJKFLLG"||fn<uintptr_t(*)(uintptr_t,void*)>(Profile::AbilityOwner)(ability,nullptr)!=component)return 0;
    return ability;
}
bool dynamic73(uintptr_t ability,uint32_t hash,float& result){
    auto map=fn<uintptr_t(*)(uintptr_t,void*)>(Profile::ParameterMap)(ability,nullptr);
    return map&&fn<bool(*)(uintptr_t,uint32_t,float*,void*)>(Profile::DynamicGet)(map,hash,&result,nullptr);
}
bool submit73(M& m,uintptr_t manager,const LiveEntity& item,float amount,int element,DamageStage73* stage=nullptr){
    auto atStage=[&](DamageStage73 value){if(stage)*stage=value;};
    atStage(DamageStage73::Identity);
    if(!identity(m,manager,item))return false;
    atStage(DamageStage73::Combat);
    auto combat=combat73(m,item.object);if(!combat)return false;
    atStage(DamageStage73::Health);
    float hp=fn<float(*)(uintptr_t,int,void*)>(Profile::Health)(combat,1010,nullptr);
    if(!std::isfinite(hp)||hp<=0)return false;
    auto ability=defaultAbility73(m,item.object,stage);if(!ability)return false;
    atStage(DamageStage73::Action);
    uintptr_t actionObject=0;
    {
        auto list=pointer(m,ability+0x68);auto array=list?pointer(m,list+0x10):0;auto count=list?m.value<int>(list+0x18):0;
        if(!array||count<0||count>64||uint64_t(count)>m.value<uint64_t>(array+0x18))return false;
        for(int i=0;i<count;i++){auto candidate=pointer(m,array+0x20+i*8);if(candidate&&name(m,candidate)=="JPDCFDIKOCK"&&pointer(m,candidate+0x80)==ability){actionObject=candidate;break;}}
        if(!actionObject)return false;
    }
    auto key=text("CrashDamageParam");uint32_t hash=fn<uint32_t(*)(uintptr_t,void*)>(Profile::ParameterHash)(key,nullptr);
    auto found=damage73.find(item.object);
    if(found!=damage73.end()&&(found->second.entity.runtime!=item.runtime||found->second.ability!=ability))damage73.erase(found);
    auto& record=damage73[item.object];
    if(!record.ability){
        auto config=damageConfig73(m,fn<uintptr_t(*)(uintptr_t,void*)>(Profile::AbilityConfig)(ability,nullptr));
        if(!config){atStage(DamageStage73::Config);damage73.erase(item.object);return false;}
        record.entity=item;record.ability=ability;record.config=config;record.present=dynamic73(ability,hash,record.before);
        if(record.present&&!std::isfinite(record.before)){atStage(DamageStage73::Parameter);damage73.erase(item.object);return false;}
    }
    atStage(DamageStage73::Parameter);
    fn<bool(*)(uintptr_t,uintptr_t,float,bool,void*)>(Profile::ParameterSet)(ability,key,amount,true,nullptr);
    float readback=0;if(!dynamic73(ability,hash,readback)||readback!=amount)return false;
    record.last=amount;
    Context64 context{};
    context.words[0]=ability;
    context.words[1]=actionObject;
    auto actionComponent=pointer(m,actionObject+0x78);
    if(!actionComponent){atStage(DamageStage73::Action);return false;}
    uint32_t actionCode=101891,a=m.value<uint32_t>(ability+0x70),b=m.value<uint32_t>(ability+0x80);
    uint32_t actionField=m.value<uint32_t>(actionObject+0xF0),componentField=m.value<uint32_t>(actionComponent+0x14);
    std::memcpy(reinterpret_cast<char*>(&context)+0x10,&actionCode,4);
    std::memcpy(reinterpret_cast<char*>(&context)+0x14,&a,4);std::memcpy(reinterpret_cast<char*>(&context)+0x18,&b,4);
    reinterpret_cast<char*>(&context)[0x1c]=m.value<uint8_t>(ability+0x7e);
    std::memcpy(reinterpret_cast<char*>(&context)+0x20,&actionField,4);
    std::memcpy(reinterpret_cast<char*>(&context)+0x24,&componentField,4);
    reinterpret_cast<char*>(&context)[0x30]=1;context.words[7]=1;
    atStage(DamageStage73::Position);
    Point at;if(!position(m,item.object,at))return false;
    using Submit=void(*)(uintptr_t,uintptr_t,uintptr_t,uintptr_t,Context64,Nullable32,Point,Point,uintptr_t,bool,Nullable32,uint32_t,bool,uint32_t,Context80,void*);
    struct Scope {int element;uintptr_t source;~Scope(){auraElement73=element;auraSource73=source;}} scope{auraElement73,auraSource73};
    auraElement73=element;auraSource73=item.object;
    fn<Submit>(Profile::CombatSubmit)(combat,item.object,record.config,text(""),context,{},at,{},0,false,{3,1},0,false,1,{},nullptr);
    atStage(DamageStage73::Submitted);
    return true;
}
void restoreDamage73(M& m,uintptr_t manager){
    if(damage73.empty())return;
    auto key=text("CrashDamageParam");auto hash=fn<uint32_t(*)(uintptr_t,void*)>(Profile::ParameterHash)(key,nullptr);
    for(auto it=damage73.begin();it!=damage73.end();){
        auto& record=it->second;
        if(identity(m,manager,record.entity)&&defaultAbility73(m,record.entity.object)==record.ability){
            float current=0;
            if(dynamic73(record.ability,hash,current)&&current==record.last){
                if(record.present)fn<bool(*)(uintptr_t,uintptr_t,float,bool,void*)>(Profile::ParameterSet)(record.ability,key,record.before,true,nullptr);
                else{auto map=fn<uintptr_t(*)(uintptr_t,void*)>(Profile::ParameterMap)(record.ability,nullptr);if(map)fn<bool(*)(uintptr_t,uint32_t,void*)>(Profile::DynamicRemove)(map,hash,nullptr);}
            }
        }
        it=damage73.erase(it);
    }
}
bool writeMemory73(uintptr_t at,const void* data,size_t size){
    auto address=ConfigSearch::Memory::address(at);
    if(address<65536||address>=(1ULL<<48)||!size||size>16||address+size<address)return false;
    iovec local{const_cast<void*>(data),size},remote{reinterpret_cast<void*>(address),size};
    return process_vm_writev(getpid(),&local,1,&remote,1,0)==ssize_t(size);
}
bool putFloat73(uintptr_t at,float value){return writeMemory73(at,&value,4);}
bool eventSubmit73(M& m,uintptr_t manager,const LiveEntity& item,float amount,DamageStage73* stage=nullptr){
    auto at=[&](DamageStage73 value){if(stage)*stage=value;};
    at(DamageStage73::Identity);
    if(!identity(m,manager,item))return false;
    at(DamageStage73::Combat);
    auto combat=combat73(m,item.object);if(!combat)return false;
    at(DamageStage73::Health);
    float hp=fn<float(*)(uintptr_t,int,void*)>(Profile::Health)(combat,1010,nullptr);
    if(!std::isfinite(hp)||hp<=0)return false;
    at(DamageStage73::EventType);
    auto klass=type(m,"HOFAKLGEMBO, Assembly-CSharp");if(!klass)return false;
    at(DamageStage73::EventCreate);
    auto event=fn<uintptr_t(*)(uintptr_t,bool,void*)>(Profile::ActivatorCreate)(klass,true,nullptr);
    if(!event||name(m,event)!="HOFAKLGEMBO")return false;
    at(DamageStage73::EventTarget);
    fn<void(*)(uintptr_t,uint32_t,void*)>(Profile::EventTarget)(event,item.runtime,nullptr);
    Point where{};if(!position(m,item.object,where)){at(DamageStage73::Position);return false;}
    putFloat73(event+0x30,amount*5.f);
    putFloat73(event+0x34,10000000.f);
    putFloat73(event+0x38,where.x);
    putFloat73(event+0x3c,where.y);
    putFloat73(event+0x40,where.z);
    at(DamageStage73::EventManager);
    auto events=pointer(m,globals(m)+0x9590);
    if(!events||name(m,events)!="ILEDLMBJPKA")return false;
    at(DamageStage73::EventDispatch);
    fn<void(*)(uintptr_t,uintptr_t,bool,void*)>(Profile::EventDispatch)(events,event,false,nullptr);
    at(DamageStage73::Submitted);
    return true;
}
void auras73(M& m,uintptr_t manager,uintptr_t actor,const std::vector<LiveEntity>& items,const std::array<Config,Count>& config,std::array<State,Count>& states){
    struct Aura {uint64_t calls=0;double next=0;std::string message="Waiting for targets";std::unordered_map<uint32_t,double> hits,retry;AuraTarget::AttackSelection hud;};
    static Aura aura[2];static uintptr_t lastWorld=0;static std::mt19937 random{0x730721};
    if(lastWorld!=manager){damage73.clear();lastWorld=manager;for(auto& a:aura){a.hits.clear();a.retry.clear();a.hud.clear();a.message="Waiting for targets";}}
    bool wanted=config[Aura1].enabled||config[Aura2].enabled||config[AttackElement].enabled;
    bool hook=combatHook73(wanted);
    bool combatApi=has({Profile::AbilityComponent,Profile::AbilityDefault,Profile::AbilityOwner,Profile::AbilityConfig,Profile::ParameterHash,
        Profile::ParameterMap,Profile::DynamicGet,Profile::DynamicRemove,Profile::ParameterSet,Profile::CombatSubmit,Profile::Health,Profile::EntityById});
    bool eventApi=has({Profile::ActivatorCreate,Profile::EventTarget,Profile::EventDispatch,Profile::ReflectionType,Profile::Health});
    bool api=hook&&(combatApi||eventApi);
    elementActor73=actor;elementChoice73=AuraOptions::elements[std::clamp(int(option(config[AttackElement],0,1)),0,7)];
    randomElement73=option(config[AttackElement],1)!=0;elementEnabled73=config[AttackElement].enabled&&hook&&actor;
    states[AttackElement]={hook,elementEnabled73.load(),elementCalls73.load(),!config[AttackElement].enabled?"Disabled":!hook?"7.3 attack hook unavailable":!actor?"Waiting for player":"7.3 attack element override"};
    for(int i=0;i<2;i++){
        auto& a=aura[i];auto& c=config[i];float frequency=std::clamp(option(c,2,1),.001f,1000.f);
        bool validFrequency=c.text.empty()||AuraOptions::parseFrequency(c.text,frequency);
        states[i]={api,c.enabled&&api&&actor,a.calls,!c.enabled?"Disabled":!api?"7.3 combat API / hook unavailable":!validFrequency?"Frequency must be 0.001 - 1000 Hz":!actor?"Waiting for player":a.message};
        if(!validFrequency)states[i].active=false;
        if(!c.enabled||!api||!validFrequency||!actor){a.hits.clear();a.retry.clear();a.hud.clear();AuraTarget::clear(i);continue;}
        a.hud.context(manager,actor);
        if(now()<a.next)continue;a.next=now()+std::min(.1,1.0/double(frequency));
        AuraOptions::Config settings{};settings.fixedDamage=std::clamp(option(c,0,100),1.f,2147483647.f);settings.radius=std::clamp(option(c,1,10),.5f,1000.f);
        settings.loop=option(c,3,1)!=0;settings.randomDamage=option(c,4)!=0;
        settings.minimumDamage=std::clamp(option(c,5,1),1.f,20000000.f);settings.maximumDamage=std::clamp(option(c,6,100),settings.minimumDamage,20000000.f);
        settings.randomElement=option(c,7)!=0;for(int bit=0;bit<8;bit++)if(option(c,8+bit,1)!=0)settings.mask|=1u<<bit;
        settings.primary=AuraOptions::elements[std::clamp(int(option(c,16)),0,7)];settings.secondary=AuraOptions::elements[std::clamp(int(option(c,17)),0,7)];
        int limit=std::clamp(int(option(c,18)),0,65536);size_t submitted=0,failed=0;DamageStage73 lastFailure=DamageStage73::Submitted;std::vector<AuraTarget::Candidate> candidates;
        std::unordered_set<uint32_t> nearby;
        for(auto& item:items){
            if(item.kind!=2||item.distance>settings.radius)continue;
            nearby.insert(item.runtime);candidates.push_back({item.object,item.runtime,item.config,item.distance});
            auto hit=a.hits.find(item.runtime);
            if(a.retry[item.runtime]>now()||!AuraOptions::capacity(submitted,limit)||(hit!=a.hits.end()&&(!settings.loop||now()-hit->second<1.0/frequency)))continue;
            auto sample=AuraOptions::sample(settings,random);if(!sample.usable)continue;
            DamageStage73 stage;
            bool success=eventApi?eventSubmit73(m,manager,item,sample.damage/sample.parts,&stage):submit73(m,manager,item,sample.damage/sample.parts,sample.primary,&stage);
            if(success&&sample.parts==2){
                bool second=eventApi?eventSubmit73(m,manager,item,sample.damage/sample.parts,&stage):submit73(m,manager,item,sample.damage/sample.parts,sample.secondary,&stage);
                if(!second){++failed;lastFailure=stage;}
            }
            if(success){a.hits[item.runtime]=now();++a.calls;++submitted;a.hud.submitted({item.object,item.runtime,item.config,item.distance});}
            else{++failed;lastFailure=stage;a.retry[item.runtime]=now()+1;}
        }
        if(nearby.empty())a.message="7.3 no monsters within radius";
        else if(submitted||failed){
            a.message="7.3 submitted "+std::to_string(submitted)+", blocked "+std::to_string(failed)+": "+
                damageStage73(failed?lastFailure:DamageStage73::Submitted);
        }
        states[i].message=a.message;
        for(auto it=a.hits.begin();it!=a.hits.end();)if(!nearby.count(it->first))it=a.hits.erase(it);else ++it;
        for(auto it=a.retry.begin();it!=a.retry.end();)if(!nearby.count(it->first))it=a.retry.erase(it);else ++it;
        auto views=a.hud.refresh(candidates,[&](const AuraTarget::Candidate& candidate,const AuraTarget::View* previous){
            AuraTarget::View view;auto combat=combat73(m,candidate.entity);if(!combat)return view;
            view.runtime=candidate.runtime;view.config=candidate.config;view.distance=candidate.distance;
            view.health=fn<float(*)(uintptr_t,int,void*)>(Profile::Health)(combat,1010,nullptr);
            view.maximum=fn<float(*)(uintptr_t,int,void*)>(Profile::Health)(combat,2000,nullptr);
            view.resource=previous?previous->resource:sceneName(m,candidate.entity);return view;
        });
        AuraTarget::publish(i,std::move(views));
    }
    if(api&&!states[Aura1].active&&!states[Aura2].active)restoreDamage73(m,manager);
}

struct SilentRoute73 {uint64_t calls=0,requests=0;uintptr_t world=0;uint32_t runtime=0,config=0;int phase=0;double phaseAt=0,next=0;std::unordered_map<uint32_t,double> attempted;};
SilentRoute73 silentPickupRoute73,silentAnchorRoute73;
void silentRoute73(M& m,uintptr_t manager,const std::vector<LiveEntity>& items,const Config& config,State& state,
                   SilentRoute73& route,bool anchors){
    bool api=has({Profile::Interact,Profile::EntityById,Profile::EntityType,Profile::SetAvatarPosition});
    if(route.world!=manager){route={};route.world=manager;}
    if(!config.enabled){route.runtime=0;route.phase=0;state={api,false,route.calls,"Disabled"};return;}
    if(!api||!manager){state={api,false,route.calls,!api?"7.3 silent API mismatch":"Waiting for world"};return;}
    double time=now();
    auto sender=singleton(m,"GHNGCJANHNG");
    if(!sender){state={api,false,route.calls,"Waiting for interaction sender"};return;}
    float radius=anchors?10000.f:std::clamp(option(config,1,30),1.f,300.f);
    using Submit=void(*)(uintptr_t,uint32_t,uint32_t,int,int,uint32_t,bool,bool,bool,uint32_t,bool,bool,void*);
    auto lookup=[&](uint32_t runtime)->uintptr_t{
        auto object=entityById(m,manager,runtime);
        return object&&live(m,object)&&m.value<uint32_t>(object+Profile::EntityRuntime)==runtime?object:0;
    };
    if(route.runtime){
        auto object=lookup(route.runtime);
        if(!object){
            ++route.calls;route.attempted[route.runtime]=time+(anchors?3600.0:3.0);
            route.runtime=0;route.phase=0;
        }else{
            Point at{};
            if(!position(m,object,at)){route.runtime=0;route.phase=0;}
            else if(route.phase==0){
                if(route.phaseAt<=0){fn<void(*)(Point,void*)>(Profile::SetAvatarPosition)(at,nullptr);route.phaseAt=time+.45;}
                else if(time>=route.phaseAt){route.phase=1;route.phaseAt=time+.55;}
            }else if(route.phase==1){
                if(time>=route.phaseAt){
                    fn<Submit>(Profile::Interact)(sender,route.runtime,route.config,0,1,0,false,false,false,0,false,false,nullptr);
                    ++route.requests;route.phase=2;route.phaseAt=time+1.0;
                }
            }else if(time>=route.phaseAt){
                if(!lookup(route.runtime))++route.calls;
                else route.attempted[route.runtime]=time+(anchors?3600.0:3.0);
                route.runtime=0;route.phase=0;
            }
        }
    }
    if(!route.runtime&&time>=route.next){
        route.next=time+.15;
        const LiveEntity* best=nullptr;
        for(auto& item:items){
            bool kind=anchors?((item.kind>=13&&item.kind<=16)||item.kind==40||item.kind==41):item.kind==22;
            if(!kind||item.distance>radius)continue;
            auto found=route.attempted.find(item.runtime);
            if(found!=route.attempted.end()&&found->second>time)continue;
            if(!identity(m,manager,item))continue;
            if(!best||item.distance<best->distance)best=&item;
        }
        if(best){route.runtime=best->runtime;route.config=best->config;route.phase=0;route.phaseAt=0;}
        for(auto it=route.attempted.begin();it!=route.attempted.end();)if(it->second<time)it=route.attempted.erase(it);else ++it;
    }
    state={api,true,route.calls,
        std::string(anchors?"7.3 silent anchors: ":"7.3 silent pickup: ")+"radius "+std::to_string(int(radius))+
        "m, "+std::to_string(route.calls)+" done, "+std::to_string(route.requests)+" requests"};
}

void gameplay73(M& m,uintptr_t actor,const std::array<Config,Count>& config,std::array<State,Count>& states,
                const std::deque<std::pair<int,int>>& commands,const std::string& builtin){
    auto manager=world(m);if(name(m,manager)!="IGCKGGHDHKB")manager=0;
    static uintptr_t scene=0;static double nextScan=0;static std::vector<LiveEntity> items;
    bool needed=config[Aura1].enabled||config[Aura2].enabled||config[AutoPickup].enabled||config[AutoChest].enabled||config[SilentPickup].enabled||config[SilentAnchors].enabled;
    if(scene!=manager){scene=manager;items.clear();nextScan=0;}
    if(needed&&actor&&manager&&now()>=nextScan){
        nextScan=now()+.1;std::vector<LiveEntity> next;if(entities(m,manager,actor,next))items=std::move(next);else items.clear();
    }
    if(!needed||!actor||!manager)items.clear();
    collect73(m,manager,items,config,states);
    silentRoute73(m,manager,items,config[SilentPickup],states[SilentPickup],silentPickupRoute73,false);
    silentRoute73(m,manager,items,config[SilentAnchors],states[SilentAnchors],silentAnchorRoute73,true);
    auras73(m,manager,actor,items,config,states);
    states[Spawn]=spawn73(m,manager,actor,config[Spawn],commands,builtin);
    story73(m,config[StorySkip],states[StorySkip]);
}

using SwitchCheck73=bool(*)(uintptr_t,uintptr_t,uintptr_t,int*,int*,bool,bool,bool,int,int,void*);
SwitchCheck73 originalSwitchCheck73=nullptr;
std::atomic<bool> fastSwitch73{false},storyCamera73{false};
std::atomic<uint64_t> switchChecks73{0},blockedCameras73{0};
bool switchCheck73(uintptr_t actor,uintptr_t target,uintptr_t data,int* fail,int* context,bool ignoreState,bool ignoreCD,bool special,int nyx,int type,void* method){
    bool enabled=fastSwitch73.load();
    if(enabled)++switchChecks73;
    return originalSwitchCheck73(actor,target,data,fail,context,ignoreState,ignoreCD||enabled,special,nyx,type,method);
}
using CameraSpawn73=bool(*)(uintptr_t,uintptr_t,void*);
CameraSpawn73 originalCameraSpawn73=nullptr;
bool cameraSpawn73(uintptr_t self,uintptr_t top,void* method){
    bool allowed=originalCameraSpawn73(self,top,method);
    if(allowed&&storyCamera73.load()){
        int type=fn<int(*)(uintptr_t,void*)>(Profile::CameraType)(self,nullptr);
        if(type==4||type==5){++blockedCameras73;return false;}
    }
    return allowed;
}
void localChecks73(M& m,const std::array<Config,Count>& config,std::array<State,Count>& states,const std::deque<std::pair<int,int>>& commands){
    bool switchAPI=has({Profile::CanSwitch});
    bool switchWanted=config[FastSwitch].enabled;
    if(switchAPI&&switchWanted&&!originalSwitchCheck73)
        switchAPI=!SafeHooks::install(SafeHooks::PartySwitch,reinterpret_cast<void*>(base+Profile::entries[Profile::CanSwitch].rva),
            reinterpret_cast<void*>(switchCheck73),reinterpret_cast<void**>(&originalSwitchCheck73));
    fastSwitch73=switchWanted&&switchAPI&&originalSwitchCheck73;
    SafeHooks::want(SafeHooks::PartySwitch,fastSwitch73);
    states[FastSwitch]={switchAPI,fastSwitch73.load(),switchChecks73.load(),!switchWanted?"Disabled":!switchAPI?"7.3 switch check unavailable":"7.3 local cooldown ignored; server cooldown still applies"};
    bool cameraAPI=has({Profile::CameraCanSpawn,Profile::CameraType,Profile::ResumeCamera});
    bool cameraWanted=config[StoryCamera].enabled&&config[StorySkip].enabled;
    if(cameraAPI&&cameraWanted&&!originalCameraSpawn73)
        cameraAPI=!SafeHooks::install(SafeHooks::StoryCamera,reinterpret_cast<void*>(base+Profile::entries[Profile::CameraCanSpawn].rva),
            reinterpret_cast<void*>(cameraSpawn73),reinterpret_cast<void**>(&originalCameraSpawn73));
    storyCamera73=cameraWanted&&cameraAPI&&originalCameraSpawn73;
    SafeHooks::want(SafeHooks::StoryCamera,storyCamera73);
    states[StoryCamera]={cameraAPI,storyCamera73.load(),blockedCameras73.load(),!config[StoryCamera].enabled?"Disabled":!cameraAPI?"7.3 camera hook unavailable":!config[StorySkip].enabled?"Enable dialogue skip first":"7.3 new dialogue camera states blocked"};
    for(auto [feature,action]:commands)if(feature==StoryCamera&&action==Restore&&cameraAPI){
        auto manager=singleton(m,"InteractionManager");
        if(manager){fn<void(*)(uintptr_t,void*)>(Profile::ResumeCamera)(manager,nullptr);states[StoryCamera].message="Camera displacement resume requested";}
        else states[StoryCamera].message="Waiting for InteractionManager";
    }
}

State camp73(M& m,uintptr_t actor,const Config& config){
    struct Saved {uint32_t runtime=0,value=0;};
    static uintptr_t scene=0;static double next=0;static uint64_t calls=0;static std::unordered_map<uintptr_t,Saved> saved;
    auto manager=world(m);if(scene!=manager){saved.clear();scene=manager;}
    bool api=has({Profile::CampSet,Profile::CampDecode,Profile::EntityById});
    if(!api)return {false,false,calls,config.enabled?"7.3 camp API mismatch":"Disabled"};
    auto decode=fn<uint32_t(*)(uint32_t,void*)>(Profile::CampDecode);
    auto set=fn<void(*)(uintptr_t,uint32_t,void*)>(Profile::CampSet);
    for(auto it=saved.begin();it!=saved.end();){
        if(!config.enabled||it->first!=actor){
            if(entityById(m,manager,it->second.runtime)==it->first&&decode(m.value<uint32_t>(it->first+0x47c),nullptr)==4001)
                set(it->first,it->second.value,nullptr);
            it=saved.erase(it);
        }else ++it;
    }
    if(config.enabled&&actor&&now()>=next){
        next=now()+.25;
        auto current=decode(m.value<uint32_t>(actor+0x47c),nullptr);
        if(current!=4001){
            if(!saved.count(actor))saved.emplace(actor,Saved{m.value<uint32_t>(actor+Profile::EntityRuntime),current});
            set(actor,4001,nullptr);++calls;
        }
    }
    bool applied=config.enabled&&actor&&decode(m.value<uint32_t>(actor+0x47c),nullptr)==4001;
    return {api,applied,calls,!config.enabled?"Disabled":!actor?"Waiting for player":applied?"7.3 player camp applied":"Waiting for camp update"};
}
