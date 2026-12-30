#include "EntitySnapshot.hpp"
#include "FeatureRuntime.hpp"
#include "Version73.hpp"
#include "features/PositionEditor.hpp"
#include <android/log.h>
#include <atomic>
#include <chrono>
#include <cstring>
#include <cstddef>
#include <cctype>
#include <elf.h>
#include <fcntl.h>
#include <link.h>
#include <mutex>
#include <sys/syscall.h>
#include <sys/uio.h>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <unistd.h>

#if defined(__aarch64__)
extern "C" int DobbyHook(void*,void*,void**);
#endif
namespace EntityDrawing {
namespace {
using Clock=std::chrono::steady_clock;
double seconds(){return std::chrono::duration<double>(Clock::now().time_since_epoch()).count();}
std::atomic<bool> wanted{false}, launched{false};
std::atomic<float> distanceLimit{200};
std::atomic<bool> teamWanted{false}, targetWanted{false},switchPending{false};
struct SwitchRequest {int slot=-1,phase=0;uint64_t guid=0,world=0,serial=0;uint32_t config=0;double expires=0,submitted=0;};
std::mutex switchMutex;
SwitchRequest pendingSwitch;
uint64_t switchSerial=0;
std::string switchNotice;
std::mutex outputMutex;
Snapshot output;
uintptr_t base=0;
std::atomic<bool> reader73{false};
void (*originalTick)(void*,void*)=nullptr;
void publish(Snapshot value){
    std::lock_guard<std::mutex> lock(outputMutex);
    static double loggedAt=0;
    if(value.status!=output.status&&seconds()-loggedAt>1){
        loggedAt=seconds();
        __android_log_print(ANDROID_LOG_INFO,"ZakoEntity","ready=%d entities=%zu: %s",value.ready,value.entities.size(),value.status.c_str());
    }
    output=std::move(value);
}
void status(const char* text){Snapshot s;s.status=text;publish(std::move(s));__android_log_print(ANDROID_LOG_INFO,"SamsaraEntities","%s",text);}
// Kernel-checked copies fail on unmapped/recycled addresses instead of dereferencing them.
// Scene data is sampled separately from the owned cosmetic meshes.
struct Memory {
    int fd=open("/proc/self/mem",O_RDONLY|O_CLOEXEC);
    ~Memory(){if(fd>=0)close(fd);}
    bool read(uintptr_t p,void* out,size_t n){
        p&=0x00ffffffffffffffULL;
        if(p<65536||p>=(1ULL<<48)||!n||n>65536||p+n<p)return false;
        if(fd>=0&&pread(fd,out,n,p)==ssize_t(n))return true;
#ifdef __NR_process_vm_readv
        iovec local{out,n},remote{reinterpret_cast<void*>(p),n};
        return syscall(__NR_process_vm_readv,getpid(),&local,1,&remote,1,0)==ssize_t(n);
#else
        return false;
#endif
    }
    template<class T>T get(uintptr_t p){T value{};read(p,&value,sizeof value);return value;}
    uintptr_t ptr(uintptr_t p){return get<uintptr_t>(p)&0x00ffffffffffffffULL;}
};
bool supported(Memory& m){
    Elf64_Ehdr eh{};
    if(!m.read(base,&eh,sizeof eh)||memcmp(eh.e_ident,ELFMAG,4)||eh.e_machine!=EM_AARCH64||
       eh.e_ident[EI_CLASS]!=ELFCLASS64||eh.e_phnum>128||eh.e_phentsize!=sizeof(Elf64_Phdr))return false;
    constexpr unsigned char expected[]={0x6d,0x85,0xe3,0x14,0x1b,0xcd,0x6b,0x50,0x8f,0x3e,0x85,0x3b,0xab,0x50,0x8c,0xc4,0x07,0x27,0x8e,0xac};
    for(unsigned i=0;i<eh.e_phnum;i++){
        Elf64_Phdr ph{};
        if(!m.read(base+eh.e_phoff+i*sizeof ph,&ph,sizeof ph)||ph.p_type!=PT_NOTE||ph.p_memsz>65536)continue;
        for(uint64_t at=0;at+12<=ph.p_memsz;){
            uint32_t n[3]{};if(!m.read(base+ph.p_vaddr+at,n,12))break;
            uint64_t name=(uint64_t(n[0])+3)&~3ULL,desc=(uint64_t(n[1])+3)&~3ULL;
            if(name+desc+12>ph.p_memsz-at)break;
            char tag[4]{};unsigned char actual[20]{};
            if(n[2]==NT_GNU_BUILD_ID&&n[0]==4&&n[1]==20&&
               m.read(base+ph.p_vaddr+at+12,tag,4)&&!memcmp(tag,"GNU",4)&&
               m.read(base+ph.p_vaddr+at+12+name,actual,20))return !memcmp(expected,actual,20);
            at+=12+name+desc;
        }
    }
    return false;
}
std::string className(Memory& m,uintptr_t object){
    char text[128]{};
    if(!object||!m.read(m.ptr(m.ptr(object)+0x50),text,sizeof(text)-1))return {};
    for(char ch:text){if(!ch)break;if(static_cast<unsigned char>(ch)<32||static_cast<unsigned char>(ch)>126)return {};}
    return text;
}
std::string managedText(Memory& m,uintptr_t p){
    int n=m.get<int>(p+0x10);if(!p||n<1||n>256)return {};
    std::u16string text(n,0);if(!m.read(p+0x14,text.data(),n*2))return {};
    std::string out;
    for(int i=0;i<n;i++){
        uint32_t c=text[i];
        if(c>=0xd800&&c<=0xdbff){if(i+1>=n||text[i+1]<0xdc00||text[i+1]>0xdfff)return {};c=0x10000+((c-0xd800)<<10)+(text[++i]-0xdc00);}
        else if(c>=0xdc00&&c<=0xdfff)return {};
        if(c<32)continue;
        if(c<128)out+=char(c);
        else if(c<2048){out+=char(0xc0|(c>>6));out+=char(0x80|(c&63));}
        else if(c<65536){out+=char(0xe0|(c>>12));out+=char(0x80|((c>>6)&63));out+=char(0x80|(c&63));}
        else{out+=char(0xf0|(c>>18));out+=char(0x80|((c>>12)&63));out+=char(0x80|((c>>6)&63));out+=char(0x80|(c&63));}
    }
    return out;
}
template<class F>F function(uintptr_t offset){return reinterpret_cast<F>(base+offset);}
std::atomic<bool> capeWanted{false}, capeMotion{true};
std::atomic<int> capeStyle{0};
std::atomic<float> capeLength{1}, capeWidth{.65f};
struct Color {float r,g,b,a;};
struct Quaternion {float x,y,z,w;};
struct CapePart {
    uintptr_t object=0,transform=0,material=0,mesh=0,vertices=0;
    uint32_t roots[5]{};
    std::vector<Point> source;
};
std::vector<CapePart> capeParts;
uintptr_t capeOwner=0,capeParent=0,capeAnimator=0,capeModelRoot=0,capeAnimatorNative=0;
uint32_t capeOwnerId=0,capeParentRoot=0;
Quaternion capeBind{0,0,0,1};
Point capePrevious{},capeScale{1,1,1};
float capeFitLength=1,capeFitWidth=.65f,capeSwing=0;
double capeRetry=0,capePreviousTime=0;
uint32_t pin(uintptr_t object){return object?function<uint32_t(*)(int,uintptr_t)>(0x47768d4)(3,object):0;}
void unpin(uint32_t root){if(root)function<void(*)(uint32_t)>(0x4776a54)(root);}
void destroyOwned(Memory& m,uintptr_t object,const char* klass){
    if(object&&className(m,object)==klass&&m.ptr(object+0x10))
        function<void(*)(uintptr_t,bool)>(0x8ffe3d0)(object,false);
}
void removeCape(Memory& m){
    for(auto& p:capeParts){
        destroyOwned(m,p.object,"GameObject");destroyOwned(m,p.material,"Material");destroyOwned(m,p.mesh,"Mesh");
        for(auto root:p.roots)unpin(root);
    }
    unpin(capeParentRoot);capeParentRoot=0;
    capeParts.clear();capeOwner=capeParent=capeAnimator=capeModelRoot=capeAnimatorNative=0;capeOwnerId=0;capeSwing=0;capePreviousTime=0;
}
uintptr_t makeString(const char* value){return function<uintptr_t(*)(const char*)>(0x43b4428)(value);}
Point worldPosition(uintptr_t transform){Point value{};function<void(*)(uintptr_t,Point*)>(0x9001238)(transform,&value);return value;}
Quaternion rotation(uintptr_t transform){Quaternion value{};function<void(*)(uintptr_t,Quaternion*)>(0x90020d8)(transform,&value);return value;}
Quaternion relativeRotation(Quaternion a,Quaternion b){
    float norm=a.x*a.x+a.y*a.y+a.z*a.z+a.w*a.w;
    if(!std::isfinite(norm)||norm<.01f)return {0,0,0,1};
    a={-a.x/norm,-a.y/norm,-a.z/norm,a.w/norm};
    return {a.w*b.x+a.x*b.w+a.y*b.z-a.z*b.y,
            a.w*b.y-a.x*b.z+a.y*b.w+a.z*b.x,
            a.w*b.z+a.x*b.y-a.y*b.x+a.z*b.w,
            a.w*b.w-a.x*b.x-a.y*b.y-a.z*b.z};
}
uintptr_t chestBone(Memory& m,uintptr_t root,uintptr_t animator){
    if(className(m,animator)=="Animator"&&m.ptr(animator+0x10)&&
       function<bool(*)(uintptr_t)>(0x109dd1cc)(animator)&&function<bool(*)(uintptr_t)>(0x109dd1c8)(animator)){
        for(int bone:{54,8,7}){
            auto transform=function<uintptr_t(*)(uintptr_t,int,void*)>(0x109e0988)(animator,bone,nullptr);
            if(className(m,transform)=="Transform"&&m.ptr(transform+0x10))return transform;
        }
    }
    std::vector<std::pair<uintptr_t,int>> nodes{{root,0}};
    uintptr_t best=0;int score=0;
    for(size_t i=0;i<nodes.size()&&i<512;i++){
        auto [transform,depth]=nodes[i];
        if(className(m,transform)!="Transform"||!m.ptr(transform+0x10))continue;
        auto text=function<uintptr_t(*)(uintptr_t,void*)>(0x8ffe494)(transform,nullptr);
        std::string name=managedText(m,text),key;
        for(unsigned char c:name)if(std::isalnum(c))key+=char(std::tolower(c));
        int candidate=key=="upperchest"||key=="bip001spine2"||key=="spine2"?3:
                      key=="chest"||key=="bip001spine1"||key=="spine1"?2:key=="spine"||key=="bip001spine"?1:0;
        if(candidate>score){score=candidate;best=transform;}
        if(score==3)break;
        if(depth>=18)continue;
        int count=function<int(*)(uintptr_t)>(0x9003ae4)(transform);
        if(count<0||count>128)continue;
        for(int c=0;c<count&&nodes.size()<512;c++)nodes.emplace_back(function<uintptr_t(*)(uintptr_t,int)>(0x9003d44)(transform,c),depth+1);
    }
    return best;
}
bool buildCape(Memory& m,uintptr_t player){
    auto root=m.ptr(player+0x1f0),animator=m.ptr(player+0x2b8);
    if(className(m,root)!="Transform"||!m.ptr(root+0x10))return false;
    auto parent=chestBone(m,root,animator);
    if(!parent)return false;
    uintptr_t shader=0;
    for(auto name:{"Sprites/Default","Unlit/Color"}){
        shader=function<uintptr_t(*)(uintptr_t,void*)>(0x9dd6348)(makeString(name),nullptr);
        if(shader&&m.ptr(shader+0x10))break;
    }
    if(!shader)return false;
    capeParent=parent;capeParentRoot=pin(parent);capeAnimator=animator;capeModelRoot=root;capeAnimatorNative=m.ptr(animator+0x10);
    capeBind=relativeRotation(rotation(parent),rotation(root));
    Point localRoot=worldPosition(root),chest=worldPosition(parent),lossy{};
    function<void(*)(uintptr_t,Point*)>(0x9003c14)(parent,&lossy);
    if(!finite(lossy)||std::abs(lossy.x)<.001f||std::abs(lossy.y)<.001f||std::abs(lossy.z)<.001f){removeCape(m);return false;}
    capeScale={1/std::abs(lossy.x),1/std::abs(lossy.y),1/std::abs(lossy.z)};
    float height=std::hypot(std::hypot(chest.x-localRoot.x,chest.y-localRoot.y),chest.z-localRoot.z);
    capeFitLength=std::clamp(height*.78f,.42f,1.3f);capeFitWidth=std::clamp(height*.48f,.3f,.8f);
    capePrevious=localRoot;
    for(int part=0;part<4;part++){
        CapePart value;
        value.object=function<uintptr_t(*)(int,void*)>(0x9577580)(4,nullptr);
        if(!value.object){removeCape(m);return false;}
        capeParts.push_back(value);auto& p=capeParts.back();p.roots[0]=pin(p.object);
        auto collider=function<uintptr_t(*)(uintptr_t,uintptr_t,void*)>(0x9577678)(p.object,makeString("MeshCollider"),nullptr);
        destroyOwned(m,collider,"MeshCollider");
        function<void(*)(uintptr_t,int)>(0x95779d4)(p.object,2);
        p.transform=function<uintptr_t(*)(uintptr_t,void*)>(0x95777e8)(p.object,nullptr);p.roots[1]=pin(p.transform);
        auto renderer=function<uintptr_t(*)(uintptr_t,uintptr_t,void*)>(0x9577678)(p.object,makeString("MeshRenderer"),nullptr);
        auto filter=function<uintptr_t(*)(uintptr_t,uintptr_t,void*)>(0x9577678)(p.object,makeString("MeshFilter"),nullptr);
        if(!p.transform||!renderer||!filter){removeCape(m);return false;}
        p.mesh=function<uintptr_t(*)(uintptr_t,void*)>(0xc53807c)(filter,nullptr);p.roots[3]=pin(p.mesh);
        if(!p.mesh){removeCape(m);return false;}
        p.vertices=function<uintptr_t(*)(uintptr_t,void*)>(0xc53adcc)(p.mesh,nullptr);p.roots[4]=pin(p.vertices);
        auto count=m.get<uint64_t>(p.vertices+0x18);
        if(count<25||count>1024){removeCape(m);return false;}
        p.source.resize(count);
        if(!m.read(p.vertices+0x20,p.source.data(),count*sizeof(Point))){removeCape(m);return false;}
        p.material=function<uintptr_t(*)(uintptr_t,void*)>(0x8f036e0)(renderer,nullptr);p.roots[2]=pin(p.material);
        if(!capeParentRoot||!p.material||std::any_of(std::begin(p.roots),std::end(p.roots),[](uint32_t handle){return !handle;})){removeCape(m);return false;}
        function<void(*)(uintptr_t,uintptr_t,void*)>(0x80e6734)(p.material,shader,nullptr);
        function<void(*)(uintptr_t,int)>(0x8f03360)(renderer,0);function<void(*)(uintptr_t,bool)>(0x8f033c4)(renderer,false);
        function<void(*)(uintptr_t,uintptr_t,bool)>(0x90023bc)(p.transform,parent,false);
        Point zero{};function<void(*)(uintptr_t,Point*)>(0x900130c)(p.transform,&zero);
        function<void(*)(uintptr_t,Point*)>(0x900222c)(p.transform,&capeScale);
        function<void(*)(uintptr_t,Quaternion*)>(0x900215c)(p.transform,&capeBind);
    }
    capeOwner=player;capeOwnerId=m.get<uint32_t>(player+0x3f4);
    __android_log_print(ANDROID_LOG_INFO,"SamsaraCape","Attached continuous cloth to chest bone, runtime=%u",capeOwnerId);
    return true;
}
void updateCape(uintptr_t manager){
    Memory m;
    if(!capeWanted){if(!capeParts.empty()||capeParentRoot)removeCape(m);return;}
    if(className(m,manager)!="LFEMMJADHPE")return;
    auto player=function<uintptr_t(*)(void*)>(0xabac65c)(nullptr);auto runtime=m.get<uint32_t>(player+0x3f4);
    if(className(m,player)!="PECHLEKMHDF"||!runtime){removeCape(m);return;}
    auto modelRoot=m.ptr(player+0x1f0);
    if(className(m,modelRoot)!="Transform"||!m.ptr(modelRoot+0x10)){removeCape(m);return;}
    if(player!=capeOwner||runtime!=capeOwnerId||modelRoot!=capeModelRoot||m.ptr(player+0x2b8)!=capeAnimator||
       m.ptr(capeAnimator+0x10)!=capeAnimatorNative||!m.ptr(capeParent+0x10))removeCape(m);
    double time=seconds();
    if(capeParts.empty()){
        if(time<capeRetry)return;capeRetry=time+3;
        if(!buildCape(m,player)){__android_log_print(ANDROID_LOG_WARN,"SamsaraCape","Waiting for compatible chest bone, mesh or shader");return;}
    }
    Point at=worldPosition(m.ptr(player+0x1f0));
    float dt=capePreviousTime?std::clamp(float(time-capePreviousTime),.001f,.1f):1.f/30;
    float speed=std::hypot(std::hypot(at.x-capePrevious.x,at.y-capePrevious.y),at.z-capePrevious.z)/dt;
    capePrevious=at;capePreviousTime=time;
    float desired=capeMotion?std::clamp(speed*.025f,0.f,.22f):0;
    capeSwing+=(desired-capeSwing)*(1-std::exp(-7*dt));
    for(size_t part=0;part<capeParts.size();part++){
        auto& p=capeParts[part];
        if(!m.ptr(p.transform+0x10)||!m.ptr(p.mesh+0x10)){removeCape(m);return;}
        float len=capeFitLength*capeLength.load(),width=capeFitWidth*capeWidth.load()/.65f;
        std::vector<Point> vertices;vertices.reserve(p.source.size());
        for(auto source:p.source){
            float u=std::clamp(source.x*.1f+.5f,0.f,1.f),v=std::clamp(.5f-source.z*.1f,0.f,1.f);
            if(part==1)u=.025f+(u-.5f)*.018f;
            if(part==2)u=.975f+(u-.5f)*.018f;
            if(part==3){v=.28f+v*.24f;u=.5f+(u-.5f)*.24f*std::max(0.f,1-std::abs(v-.4f)/.12f);}
            float wave=capeMotion?std::sin(float(time)*2.6f-v*3.5f+u*.8f)*.014f*v*v:0;
            vertices.push_back({(u-.5f)*width*(.88f+.12f*v),-v*len*(.96f+.04f*(1-std::abs(u*2-1))),
                                -.12f-v*v*(.08f+capeSwing)+wave-(part?.003f:0)});
        }
        memcpy(reinterpret_cast<void*>(p.vertices+0x20),vertices.data(),vertices.size()*sizeof(Point));
        function<void(*)(uintptr_t,uintptr_t,void*)>(0xc53addc)(p.mesh,p.vertices,nullptr);
        Color baseColor{};
        switch(capeStyle.load()){
            case 1:baseColor={.3f,.13f,.24f,1};break;
            case 2:baseColor={.28f,.045f,.07f,1};break;
            case 3:baseColor={.055f,.16f,.34f,1};break;
            default:baseColor={.09f,.065f,.18f,1};break;
        }
        Color trim=capeStyle==1?Color{.94f,.66f,.78f,1}:capeStyle==3?Color{.61f,.83f,1,1}:Color{.86f,.72f,.39f,1};
        function<void(*)(uintptr_t,Color,void*)>(0x80e679c)(p.material,part?trim:baseColor,nullptr);
    }
}

#include "OutlineGlow.hpp"

std::string sceneName(Memory& m,uintptr_t entity,bool all=false){
    std::string result;
    for(unsigned offset:{0x268u,0x1e0u,0xe8u,0x110u}){
        auto object=m.ptr(entity+offset);
        if(className(m,object)!="GameObject"||!m.ptr(object+0x10))continue;
        auto text=function<uintptr_t(*)(void*,void*)>(0x8ffe494)(reinterpret_cast<void*>(object),nullptr);
        auto name=managedText(m,text);
        if(name.empty())continue;
        if(!all&&name!="Root"&&name!="Avatar"&&name!="Monster")return name;
        if(!result.empty())result+=' ';result+=name;
    }
    auto text=m.ptr(entity+0x280);
    if(all&&className(m,text)=="String"){result+=' ';result+=managedText(m,text);}
    return result;
}
void readTeam(Memory& m,uintptr_t manager,uintptr_t player,Snapshot& next){
    if(!teamWanted)return;
    auto globals=m.ptr(base+0x158095a0),team=m.ptr(globals+0x9640),items=m.ptr(globals+0x9200);
    if(className(m,team)!="NGCHJLOGLKJ"||className(m,items)!="PIDAHDPFKBG")return;
    auto list=function<uintptr_t(*)(uintptr_t,void*)>(0xcf8e2f0)(team,nullptr);
    auto array=m.ptr(list+0x10);int count=m.get<int>(list+0x18),version=m.get<int>(list+0x1c);
    if(!array||count<0||count>8||uint64_t(count)>m.get<uint64_t>(array+0x18))return;
    for(int i=0;i<std::min(count,4);i++){
        auto guid=m.get<uint64_t>(array+0x20+i*8);
        if(!guid)continue;
        auto role=function<uintptr_t(*)(uintptr_t,uint64_t,void*)>(0xce439b8)(items,guid,nullptr);
        if(className(m,role)!="LOPOKBINJOP"||m.get<uint64_t>(role+0x38)!=guid)continue;
        auto runtime=m.get<uint32_t>(role+0x2ac);
        auto avatar=runtime?function<uintptr_t(*)(uintptr_t,uint32_t,void*)>(0x7e7e434)(manager,runtime,nullptr):0;
        auto& member=next.team[i];member.runtime=runtime;member.guid=guid;
        if(className(m,avatar)=="PECHLEKMHDF"){
            member.config=m.get<uint32_t>(avatar+0x448);member.icon=sceneName(m,avatar,true);
            member.active=avatar==player;
        }else{
            auto config=m.get<uint32_t>(role+0x2b4);
            if(config>=10000000&&config<10010000)member.config=config;
        }
    }
    if(m.ptr(list+0x10)!=array||m.get<int>(list+0x18)!=count||m.get<int>(list+0x1c)!=version||m.ptr(globals+0x9640)!=team){next.team={};return;}
    next.teamReady=true;
}
void finishSwitch(uint64_t serial,const char* notice){
    std::lock_guard<std::mutex> lock(switchMutex);
    if(pendingSwitch.serial!=serial)return;
    pendingSwitch={};switchPending=false;
    if(notice&&*notice)switchNotice=notice;
}
void processSwitch(uintptr_t manager){
    SwitchRequest request;
    {std::lock_guard<std::mutex> lock(switchMutex);request=pendingSwitch;}
    if(request.slot<0)return;
    if(request.world!=manager||seconds()>request.expires){finishSwitch(request.serial,"Switch request expired");return;}
    Memory m;
    if(className(m,manager)!="LFEMMJADHPE"){finishSwitch(request.serial,"Cannot switch character now");return;}
    auto player=function<uintptr_t(*)(void*)>(0xabac65c)(nullptr);
    if(className(m,player)!="PECHLEKMHDF"){finishSwitch(request.serial,"Cannot switch character now");return;}
    if(m.get<uint64_t>(player+0x558)==request.guid){
        __android_log_print(ANDROID_LOG_INFO,"SamsaraParty","Switch confirmed, guid=%llu",static_cast<unsigned long long>(request.guid));
        finishSwitch(request.serial,"");return;
    }
    if(request.phase){
        auto reply=GameFeatures::partyReply();
        if(reply.receivedAt>=request.submitted&&reply.error){
            auto notice="Server rejected switch (code "+std::to_string(reply.error)+")";
            finishSwitch(request.serial,notice.c_str());
        }
        return;
    }
    Snapshot current;readTeam(m,manager,player,current);
    if(!current.teamReady||current.team[request.slot].guid!=request.guid||current.team[request.slot].config!=request.config){
        finishSwitch(request.serial,"Team changed; tap the portrait again");return;
    }
    auto globals=m.ptr(base+0x158095a0),controller=m.ptr(globals+0x8c40);
    if(className(m,controller)!="HBIJFOJIFAH"){finishSwitch(request.serial,"Cannot switch character now");return;}
    {
        std::lock_guard<std::mutex> lock(switchMutex);
        if(pendingSwitch.serial!=request.serial)return;
        pendingSwitch.phase=1;pendingSwitch.submitted=seconds();pendingSwitch.expires=seconds()+2;
    }
    bool accepted=function<bool(*)(uintptr_t,uint64_t,uint32_t,bool,bool,bool,bool,bool,bool,void*)>(0xce0e610)
        (controller,request.guid,0,false,false,false,false,false,false,nullptr);
    __android_log_print(ANDROID_LOG_INFO,"SamsaraParty","Switch requested, slot=%d accepted=%d reason=%d",request.slot+1,accepted,m.get<int>(controller+0x1d4));
    if(!accepted){finishSwitch(request.serial,"Cannot switch character now");return;}
    std::lock_guard<std::mutex> lock(switchMutex);
    if(pendingSwitch.serial==request.serial){pendingSwitch.phase=1;pendingSwitch.expires=seconds()+2;}
}
struct RayHit {uintptr_t collider;Point point,normal;int face,internalFace;float distance,uv[2];int id,tag,surface,layer;};
static_assert(sizeof(RayHit)==0x48&&offsetof(RayHit,layer)==0x40);
struct Aim {Ray ray{};uintptr_t hit=0,blocker=0;float hitDistance=500,blockDistance=500;bool valid=false;};
Aim aimFrame(Memory& m,void* camera,Viewport viewport){
    Aim result;
    if(!targetWanted||viewport.w<=0||viewport.h<=0)return result;
    Point center{(.5f-viewport.x)/viewport.w,(.5f-viewport.y)/viewport.h,0};
    if(center.x<0||center.x>1||center.y<0||center.y>1)return result;
    function<void(*)(void*,Point*,Ray*)>(0xc806b98)(camera,&center,&result.ray);
    auto& ray=result.ray;
    float length=std::hypot(std::hypot(ray.direction.x,ray.direction.y),ray.direction.z);
    if(!finite(ray.origin)||!finite(ray.direction)||length<.001f)return result;
    ray.direction={ray.direction.x/length,ray.direction.y/length,ray.direction.z/length};result.valid=true;
    auto cast=[&](bool ignoreDynamic,int trigger,uintptr_t& transform,float& distance){
        RayHit hit{};
        if(!function<bool(*)(Point*,Point*,RayHit*,float,int64_t,int,bool,bool)>(0x112f5980)
            (&ray.origin,&ray.direction,&hit,500.f,-1,trigger,ignoreDynamic,false)||!hit.collider)return;
        auto candidate=function<uintptr_t(*)(RayHit*,void*)>(0x112f5fd0)(&hit,nullptr);
        if(className(m,candidate)=="Transform"&&m.ptr(candidate+0x10)&&std::isfinite(hit.distance)&&hit.distance>=0){transform=candidate;distance=hit.distance;}
    };
    cast(false,2,result.hit,result.hitDistance);
    cast(true,1,result.blocker,result.blockDistance);
    return result;
}
float modelIntersection(Memory& m,uintptr_t entity,const Ray& ray,bool& available){
    available=false;
    auto visual=m.ptr(entity+0x320),array=m.ptr(visual+0x68);
    auto count=m.get<uint64_t>(array+0x18);
    if(!array||count==0||count>128)return 501;
    float closest=501;
    for(uint64_t i=0;i<count;i++){
        auto renderer=m.ptr(array+0x20+i*8);auto kind=className(m,renderer);
        if((kind!="SkinnedMeshRenderer"&&kind!="MeshRenderer")||!m.ptr(renderer+0x10))continue;
        available=true;
        if(!function<bool(*)(uintptr_t)>(0x8f03330)(renderer))continue;
        Bounds bounds{};function<void(*)(uintptr_t,Bounds*)>(0x8f03004)(renderer,&bounds);
        if(!finite(bounds.extents)||std::max({bounds.extents.x,bounds.extents.y,bounds.extents.z})>60)continue;
        float distance;
        if(rayBounds(ray,bounds,distance)&&distance<closest)closest=distance;
    }
    return closest;
}
bool aimsAt(Memory& m,uintptr_t hit,uintptr_t entity){
    if(!hit)return false;
    for(auto offset:{0x1f0u,0x108u}){
        auto root=m.ptr(entity+offset);
        if(className(m,root)=="Transform"&&m.ptr(root+0x10)&&
           (root==hit||function<bool(*)(uintptr_t,uintptr_t)>(0x9003c58)(hit,root)))return true;
    }
    return false;
}
void readHealth(Memory& m,uintptr_t entity,Target& target){
    auto owner=m.ptr(entity+0x1c0),components=m.ptr(owner+0x78);
    auto count=m.get<uint64_t>(components+0x18);
    if(className(m,owner)!="NPGGJPICNPG"||m.ptr(owner+0x38)!=entity||count>256)return;
    for(uint64_t i=0;i<count;i++){
        auto component=m.ptr(components+0x20+i*8);
        if(className(m,component)!="EJKHKEGPOAJ"||m.ptr(component+0x28)!=entity)continue;
        float hp=function<float(*)(void*,int,void*)>(0x9622ac0)(reinterpret_cast<void*>(component),1010,nullptr);
        float maximum=function<float(*)(void*,int,void*)>(0x9622ac0)(reinterpret_cast<void*>(component),2000,nullptr);
        if(std::isfinite(hp)&&std::isfinite(maximum)&&hp>=0&&maximum>0&&hp<=maximum*1.01f){target.hp=hp;target.maxHp=maximum;target.healthKnown=true;}
        return;
    }
}
void sampleEditor(uintptr_t manager){
    if(!PositionEditor::enabled())return;
    Memory m;if(className(m,manager)!="LFEMMJADHPE")return;
    auto player=function<uintptr_t(*)(void*)>(0xabac65c)(nullptr);
    if(className(m,player)!="PECHLEKMHDF")return;
    Point at=function<Point(*)(void*,void*)>(0x9547ae8)(reinterpret_cast<void*>(player),nullptr);
    if(!finite(at))return;
    auto camera=function<void*(*)()>(0xc806d20)();
    if(!camera||className(m,reinterpret_cast<uintptr_t>(camera))!="Camera"||!m.ptr(reinterpret_cast<uintptr_t>(camera)+0x10))return;
    Viewport rect{};function<void(*)(void*,Viewport*)>(0xc805b24)(camera,&rect);
    auto root=m.ptr(base+0x158095a0),sceneManager=m.ptr(root+0x8c40);
    uint32_t scene=m.get<uint32_t>(sceneManager+0x208);if(!scene)return;
    PositionEditor::sample(manager,scene,{at.x,at.y,at.z},[&](PositionEditor::Point point,PositionEditor::Point& screen){
        Point world{point.x,point.y,point.z};
        auto relative=function<Point(*)(Point,void*)>(0x97f5ff8)(world,nullptr);Point projected{},result{};
        if(!finite(relative))return false;
        function<void(*)(void*,Point*,bool,Point*)>(0xc8068fc)(camera,&relative,false,&projected);
        if(!toScreen(projected,rect,result))return false;
        screen={result.x,result.y,result.z};return true;
    });
}
void sample(uintptr_t manager){
    Snapshot next;next.sampledAt=seconds();next.world=manager;
    auto fail=[&](const char* reason){next.status=reason;publish(std::move(next));};
    Memory m;
    if(className(m,manager)!="LFEMMJADHPE"){fail("Waiting for world / readable memory");return;}
    auto player=function<uintptr_t(*)(void*)>(0xabac65c)(nullptr);
    if(className(m,player)!="PECHLEKMHDF"||!m.get<uint32_t>(player+0x3f4)){fail("Waiting for player");return;}
    auto position=function<Point(*)(void*,void*)>(0x9547ae8);
    Point origin=position(reinterpret_cast<void*>(player),nullptr);
    readTeam(m,manager,player,next);
    if(!finite(origin)){fail("Player position unavailable");return;}
    auto list=m.ptr(manager+0x180),array=m.ptr(list+0x10);
    int count=m.get<int>(list+0x18),version=m.get<int>(list+0x1c);
    if(!array||count<0||count>65536||uint64_t(count)>m.get<uint64_t>(array+0x18)){fail("Entity list unavailable");return;}
    std::vector<uintptr_t> objects(count);
    for(size_t offset=0;offset<objects.size();offset+=4096){
        size_t size=std::min(size_t(4096),objects.size()-offset);
        if(!m.read(array+0x20+offset*sizeof(uintptr_t),objects.data()+offset,size*sizeof(uintptr_t))){fail("Entity list read failed");return;}
    }
    auto camera=function<void*(*)()>(0xc806d20)();Viewport rect{};
    if(!camera||className(m,reinterpret_cast<uintptr_t>(camera))!="Camera"||!m.ptr(reinterpret_cast<uintptr_t>(camera)+0x10)){
        fail("Waiting for main camera");return;
    }
    function<void(*)(void*,Viewport*)>(0xc805b24)(camera,&rect);
    struct Name { uint32_t runtime; std::string text; double updated; };
    static std::unordered_map<uintptr_t,Name> names;
    auto aim=aimFrame(m,camera,rect);
    float targetDepth=501;
    unsigned nameCalls=0;
    if(names.size()>2048)names.clear();
    for(auto object:objects){
        object&=0x00ffffffffffffffULL;if(!object)continue;
        auto cls=className(m,object);if(cls.empty())continue;
        Entity e;e.address=object;e.character=cls=="PECHLEKMHDF";
        if(e.character)next.characters++;else next.others++;
        // Count includes the local player, but its label/line would obscure the camera.
        if(object==player)continue;
        e.config=m.get<uint32_t>(object+0x448);e.runtime=m.get<uint32_t>(object+0x3f4);e.type=m.get<int>(object+0x404);
        if(!e.config||!e.runtime)continue;
        Point at=position(reinterpret_cast<void*>(object),nullptr);
        if(!finite(at))continue;
        e.distance=std::hypot(std::hypot(at.x-origin.x,at.y-origin.y),at.z-origin.z);
        if(!std::isfinite(e.distance))continue;
        float depth=501;
        if(cls=="GHADAKGCNPJ"&&aim.valid){
            bool modelAvailable=false;
            depth=modelIntersection(m,object,aim.ray,modelAvailable);
            if(!modelAvailable&&aimsAt(m,aim.hit,object))depth=aim.hitDistance;
            if(aim.blocker&&aim.blockDistance+.12f<depth&&!aimsAt(m,aim.blocker,object)&&!aimsAt(m,aim.blocker,player))depth=501;
        }
        if(depth<targetDepth){
            targetDepth=depth;
            e.name=sceneName(m,object);if(e.name.empty())e.name=cls;e.icon=sceneName(m,object,true);
            next.target.entity=e;next.target.valid=true;readHealth(m,object,next.target);
        }
        if(!wanted.load()||e.distance>distanceLimit.load()||next.entities.size()>=1024)continue;
        auto relative=function<Point(*)(Point,void*)>(0x97f5ff8)(at,nullptr);Point projected{};
        if(!finite(relative))continue;
        function<void(*)(void*,Point*,bool,Point*)>(0xc8068fc)(camera,&relative,false,&projected);
        if(!toScreen(projected,rect,e.screen))continue;
        e.name=cls;
        // Resolve the actual scene object's name, rather than replacing it with a category.
        // Calls are capped per sample; unresolved entities use their actual managed class name.
        auto cached=names.find(object);
        if(cached!=names.end()&&cached->second.runtime==e.runtime)e.name=cached->second.text;
        if(nameCalls<8&&(cached==names.end()||cached->second.runtime!=e.runtime||next.sampledAt-cached->second.updated>5)){
            for(unsigned offset:{0x1e0u,0x268u}){
                auto go=m.ptr(object+offset);
                if(className(m,go)!="GameObject"||!m.ptr(go+0x10))continue;
                auto text=function<uintptr_t(*)(void*,void*)>(0x8ffe494)(reinterpret_cast<void*>(go),nullptr);nameCalls++;
                auto raw=managedText(m,text);if(!raw.empty())e.name=std::move(raw);
                names[object]={e.runtime,e.name,next.sampledAt};
                break;
            }
        }
        next.entities.push_back(std::move(e));

    }
    if(m.ptr(manager+0x180)!=list||m.ptr(list+0x10)!=array||m.get<int>(list+0x18)!=count||m.get<int>(list+0x1c)!=version||
       m.get<uint32_t>(player+0x3f4)==0){fail("Scene changed; waiting for next sample");return;}
    next.ready=true;next.status="Live entity drawing";publish(std::move(next));
}
void tick(void* manager,void* method){
    originalTick(manager,method);
    if(reader73){
        static thread_local bool in73=false;
        static double previous73=0;
        if(in73)return;
        in73=true;
        double time=seconds();
        if(time-previous73>=1.0/30.0){
            previous73=time;
            publish(Version73::sample(base,wanted.load(),teamWanted.load(),distanceLimit.load()));
        }
        if(GameFeatures::wanted())GameFeatures::tick(base);
        Version73::glowTick(base);
        Version73::capeTick(base);
        in73=false;return;
    }
    static thread_local bool inside=false;
    static double previous=0;
    if((!wanted.load()&&!teamWanted.load()&&!targetWanted.load()&&!capeWanted.load()&&!switchPending.load()&&!glowWanted.load()&&!glowHasObjects.load()&&capeParts.empty()&&!GameFeatures::wanted())||inside)return;
    double now=seconds();
    inside=true;
    auto started=Clock::now();
    if(now-previous>=1.0/30.0){
        previous=now;
        try{sampleEditor(reinterpret_cast<uintptr_t>(manager));}catch(...){PositionEditor::reset();}
        try{updateGlow(reinterpret_cast<uintptr_t>(manager));}catch(...){glowBlocked=true;Memory m;clearGlow(m);glowError("Outline rendering stopped after an engine exception");}
        try{processSwitch(reinterpret_cast<uintptr_t>(manager));updateCape(reinterpret_cast<uintptr_t>(manager));if(wanted.load()||teamWanted.load()||targetWanted.load())sample(reinterpret_cast<uintptr_t>(manager));}catch(...){status("Entity sampling failed");}
    }
    auto sampled=Clock::now();
    try{if(GameFeatures::wanted())GameFeatures::tick(base);}catch(...){__android_log_print(ANDROID_LOG_ERROR,"SamsaraFeatures","Feature tick stopped after an exception");}
    auto finished=Clock::now();
    float sampleMs=std::chrono::duration<float,std::milli>(sampled-started).count();
    float featureMs=std::chrono::duration<float,std::milli>(finished-sampled).count();
    static double nextSlowLog=0;
    if(sampleMs+featureMs>16&&now>=nextSlowLog){
        nextSlowLog=now+5;
        __android_log_print(ANDROID_LOG_WARN,"ZakoPerf","entity/editor/glow=%.2fms features=%.2fms",sampleMs,featureMs);
    }
    inside=false;
}
int locate(dl_phdr_info* info,size_t,void*){
    if(info->dlpi_name&&strstr(info->dlpi_name,"libyuanshen.so")){base=info->dlpi_addr;return 1;}return 0;
}
void worker(){
#if defined(__aarch64__)
    for(int attempt=0;attempt<240&&!base;attempt++){
        dl_iterate_phdr(locate,nullptr);
        if(!base){
            FILE* f=fopen("/proc/self/maps","r");
            if(f){char line[1024];while(fgets(line,sizeof line,f)){
                unsigned long long a,b,offset;char permissions[5];
                if(strstr(line,"libyuanshen.so")&&sscanf(line,"%llx-%llx %4s %llx",&a,&b,permissions,&offset)==4&&offset==0){base=a;break;}
            }fclose(f);}
        }
        if(!base)std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
    if(!base){status("Game library not loaded; restart game to retry");return;}
    Memory m;
    if(Version73::supported(base)){
        auto address=Version73::tickAddress(base);
        if(!address){status("7.3 SDK / native signature mismatch");return;}
        reader73=true;
        if(DobbyHook(reinterpret_cast<void*>(address),reinterpret_cast<void*>(tick),reinterpret_cast<void**>(&originalTick))||!originalTick){
            status("Unable to install 7.3 scene callback");return;
        }
        status("7.3 waiting for world / player");return;
    }
    if(!supported(m)){status("Unsupported game build or memory access denied");return;}
    // Reject an already modified tick entry. Do not chain an unknown patch.
    if(m.get<uint32_t>(base+0x7e8cb08)!=0xd101c3ff){status("Game Tick already modified; restart without conflicting modules");return;}
    if(DobbyHook(reinterpret_cast<void*>(base+0x7e8cb08),reinterpret_cast<void*>(tick),reinterpret_cast<void**>(&originalTick))||!originalTick){
        status("Unable to install entity sampling callback");return;
    }
    status("Waiting for world / entity drawing enabled");
#else
    status("Live game reader requires ARM64");
#endif
}
}
void configure(bool enabled,float range){
    distanceLimit=std::isfinite(range)?std::clamp(range,1.f,5000.f):200.f;
    wanted=enabled;
    if(!enabled){std::lock_guard<std::mutex> lock(outputMutex);output.entities.clear();if(!teamWanted&&!targetWanted)output.ready=false;}
}
bool requestSwitch(int slot,uint64_t guid,uint32_t config){
    if(slot<0||slot>=4||!guid||!config)return false;
    if(reader73)return Version73::switchCharacter(slot,guid,config);
    Snapshot current;
    {std::lock_guard<std::mutex> lock(outputMutex);current=output;}
    if(!canRequestSwitch(current,slot,guid,config,seconds()))return false;
    std::lock_guard<std::mutex> lock(switchMutex);
    if(switchPending)return false;
    pendingSwitch={slot,0,guid,current.world,++switchSerial,config,seconds()+.8};switchPending=true;
    return true;
}
std::string takeSwitchNotice(){std::lock_guard<std::mutex> lock(switchMutex);std::string result;result.swap(switchNotice);return result;}
void configureGlow(GlowOptions options){
    if(reader73){Version73::glowConfigure(sanitizeGlow(options));return;}
    options=sanitizeGlow(options);std::lock_guard<std::mutex> lock(glowMutex);
    if(!options.enabled)glowReset=true;glowOptions=options;glowWanted=options.enabled;
}
std::string takeGlowNotice(){
    if(reader73){auto notice=Version73::takeGlowNotice();if(!notice.empty())return notice;}
    std::lock_guard<std::mutex> lock(glowMutex);std::string result;result.swap(glowNotice);return result;
}
void configureHud(bool team,bool target){teamWanted=team;targetWanted=target;}
void configureCape(bool enabled,int style,float length,float width,bool motion){
    if(reader73){Version73::capeConfigure(enabled,style,length,width,motion);return;}
    capeStyle=std::clamp(style,0,3);capeLength=std::isfinite(length)?std::clamp(length,.4f,1.5f):1;
    capeWidth=std::isfinite(width)?std::clamp(width,.3f,1.2f):.65f;capeMotion=motion;capeWanted=enabled;
}
void start(){bool expected=false;if(launched.compare_exchange_strong(expected,true))std::thread(worker).detach();}
Snapshot snapshot(){std::lock_guard<std::mutex> lock(outputMutex);return output;}
}
