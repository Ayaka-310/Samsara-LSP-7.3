#pragma once
// 7.3 cape: continuous cloth strips attached to the player's chest bone.
struct CapeQuat73 {float x=0,y=0,z=0,w=1;};
struct CapeColor73 {float r=1,g=1,b=1,a=1;};
struct CapePart73 {
    uintptr_t object=0,transform=0,material=0,mesh=0,vertices=0;
    uint32_t roots[5]{};
    std::vector<Point> source;
};
std::mutex capeMutex73;
bool capeWanted73=false,capeMotion73=true;
int capeStyle73=0;
float capeLength73=1,capeWidth73=.65f;
std::vector<CapePart73> capeParts73;
uintptr_t capeOwner73=0,capeParent73=0,capeAnimator73=0,capeModelRoot73=0,capeAnimatorNative73=0;
uint32_t capeOwnerId73=0,capeParentRoot73=0;
CapeQuat73 capeBind73{0,0,0,1};
Point capePrevious73{},capeScale73{1,1,1};
float capeFitLength73=1,capeFitWidth73=.65f,capeSwing73=0;
double capeRetry73=0,capePreviousTime73=0;
template<class F>F capeFn(uintptr_t rva){return reinterpret_cast<F>(base+rva);}
void capeConfigure(bool enabled,int style,float length,float width,bool motion){
    std::lock_guard<std::mutex> lock(capeMutex73);
    capeWanted73=enabled;capeStyle73=std::clamp(style,0,3);
    capeLength73=std::isfinite(length)?std::clamp(length,.4f,1.5f):1.f;
    capeWidth73=std::isfinite(width)?std::clamp(width,.3f,1.2f):.65f;
    capeMotion73=motion;
}
void capeDestroy73(M& m,uintptr_t object,const char* klass){
    if(object&&name(m,object)==klass&&live(m,object))
        capeFn<void(*)(uintptr_t,bool,void*)>(0x8e6f9c4)(object,false,nullptr);
}
void capeRemove73(M& m){
    for(auto& part:capeParts73){
        capeDestroy73(m,part.object,"GameObject");
        capeDestroy73(m,part.material,"Material");
        capeDestroy73(m,part.mesh,"Mesh");
        for(auto root:part.roots)unpin(root);
    }
    unpin(capeParentRoot73);capeParentRoot73=0;
    capeParts73.clear();
    capeOwner73=capeParent73=capeAnimator73=capeModelRoot73=capeAnimatorNative73=0;
    capeOwnerId73=0;capeSwing73=0;capePreviousTime73=0;
}
Point capeWorldPosition73(M& m,uintptr_t transform){
    Point value{};capeFn<void(*)(uintptr_t,Point*,void*)>(0x8e726d4)(transform,&value,nullptr);return value;
}
CapeQuat73 capeRotation73(M& m,uintptr_t transform){
    CapeQuat73 value{};capeFn<void(*)(uintptr_t,CapeQuat73*,void*)>(0x8e73574)(transform,&value,nullptr);return value;
}
CapeQuat73 capeRelativeRotation73(CapeQuat73 a,CapeQuat73 b){
    float norm=a.x*a.x+a.y*a.y+a.z*a.z+a.w*a.w;
    if(!std::isfinite(norm)||norm<.01f)return {0,0,0,1};
    a={-a.x/norm,-a.y/norm,-a.z/norm,a.w/norm};
    return {a.w*b.x+a.x*b.w+a.y*b.z-a.z*b.y,
            a.w*b.y-a.x*b.z+a.y*b.w+a.z*b.x,
            a.w*b.z+a.x*b.y-a.y*b.x+a.z*b.w,
            a.w*b.w-a.x*b.x-a.y*b.y-a.z*b.z};
}
uintptr_t capeChestBone73(M& m,uintptr_t root,uintptr_t animator){
    if(name(m,animator)=="Animator"&&live(m,animator)&&
       capeFn<bool(*)(uintptr_t,void*)>(0x1316ad04)(animator,nullptr)&&
       capeFn<bool(*)(uintptr_t,void*)>(0x1316ad00)(animator,nullptr)){
        for(int bone:{54,8,7}){
            auto transform=capeFn<uintptr_t(*)(uintptr_t,int,void*)>(0x1316e380)(animator,bone,nullptr);
            if(name(m,transform)=="Transform"&&live(m,transform))return transform;
        }
    }
    std::vector<std::pair<uintptr_t,int>> nodes{{root,0}};
    uintptr_t best=0;int score=0;
    for(size_t i=0;i<nodes.size()&&i<512;i++){
        auto transform=nodes[i].first;int depth=nodes[i].second;
        if(name(m,transform)!="Transform"||!live(m,transform))continue;
        auto object=capeFn<uintptr_t(*)(uintptr_t,void*)>(0x8e6fa88)(transform,nullptr);
        std::string textName=stringValue(m,object),key;
        for(unsigned char c:textName)if(std::isalnum(c))key+=char(std::tolower(c));
        int candidate=key=="upperchest"||key=="bip001spine2"||key=="spine2"?3:
                      key=="chest"||key=="bip001spine1"||key=="spine1"?2:key=="spine"||key=="bip001spine"?1:0;
        if(candidate>score){score=candidate;best=transform;}
        if(score==3)break;
        if(depth>=18)continue;
        int count=capeFn<int(*)(uintptr_t,void*)>(0x8e74eec)(transform,nullptr);
        if(count<0||count>128)continue;
        for(int c=0;c<count&&nodes.size()<512;c++)nodes.emplace_back(capeFn<uintptr_t(*)(uintptr_t,int,void*)>(0x8e7514c)(transform,c,nullptr),depth+1);
    }
    return best;
}
bool capeBuild73(M& m,uintptr_t player){
    auto root=pointer(m,player+Profile::EntityTransform);
    auto animator=pointer(m,player+0x70);
    if(name(m,root)!="Transform"||!live(m,root))return false;
    auto parent=capeChestBone73(m,root,animator);
    if(!parent)return false;
    uintptr_t shader=0;
    for(const char* shaderName:{"Sprites/Default","Unlit/Color"}){
        auto textName=text(shaderName);uint32_t textRoot=pin(textName);
        shader=capeFn<uintptr_t(*)(uintptr_t,void*)>(0x90cb2ec)(textName,nullptr);
        unpin(textRoot);
        if(shader&&live(m,shader))break;
    }
    if(!shader)return false;
    capeParent73=parent;capeParentRoot73=pin(parent);
    capeAnimator73=animator;capeModelRoot73=root;capeAnimatorNative73=pointer(m,animator+0x10);
    capeBind73=capeRelativeRotation73(capeRotation73(m,parent),capeRotation73(m,root));
    Point localRoot=capeWorldPosition73(m,root),chest=capeWorldPosition73(m,parent),lossy{};
    capeFn<void(*)(uintptr_t,Point*,void*)>(0x8e7501c)(parent,&lossy,nullptr);
    if(!std::isfinite(lossy.x)||!std::isfinite(lossy.y)||!std::isfinite(lossy.z)||
       std::abs(lossy.x)<.001f||std::abs(lossy.y)<.001f||std::abs(lossy.z)<.001f){capeRemove73(m);return false;}
    capeScale73={1/std::abs(lossy.x),1/std::abs(lossy.y),1/std::abs(lossy.z)};
    float height=std::hypot(std::hypot(chest.x-localRoot.x,chest.y-localRoot.y),chest.z-localRoot.z);
    capeFitLength73=std::clamp(height*.78f,.42f,1.3f);
    capeFitWidth73=std::clamp(height*.48f,.3f,.8f);
    capePrevious73=localRoot;
    for(int part=0;part<4;part++){
        CapePart73 value;
        value.object=capeFn<uintptr_t(*)(int,void*)>(0xbf03154)(4,nullptr);
        if(!value.object){capeRemove73(m);return false;}
        capeParts73.push_back(value);
        auto& p=capeParts73.back();
        p.roots[0]=pin(p.object);
        auto colliderName=text("MeshCollider");uint32_t colliderRoot=pin(colliderName);
        auto collider=capeFn<uintptr_t(*)(uintptr_t,uintptr_t,void*)>(0xbf0324c)(p.object,colliderName,nullptr);
        unpin(colliderRoot);
        capeDestroy73(m,collider,"MeshCollider");
        capeFn<void(*)(uintptr_t,int,void*)>(0xbf035a4)(p.object,2,nullptr);
        p.transform=capeFn<uintptr_t(*)(uintptr_t,void*)>(0xbf033bc)(p.object,nullptr);
        p.roots[1]=pin(p.transform);
        auto rendererName=text("MeshRenderer");uint32_t rendererRoot=pin(rendererName);
        auto renderer=capeFn<uintptr_t(*)(uintptr_t,uintptr_t,void*)>(0xbf0324c)(p.object,rendererName,nullptr);
        unpin(rendererRoot);
        auto filterName=text("MeshFilter");uint32_t filterRoot=pin(filterName);
        auto filter=capeFn<uintptr_t(*)(uintptr_t,uintptr_t,void*)>(0xbf0324c)(p.object,filterName,nullptr);
        unpin(filterRoot);
        if(!p.transform||!renderer||!filter){capeRemove73(m);return false;}
        p.mesh=capeFn<uintptr_t(*)(uintptr_t,void*)>(0x10ea677c)(filter,nullptr);
        p.roots[3]=pin(p.mesh);
        if(!p.mesh){capeRemove73(m);return false;}
        p.vertices=capeFn<uintptr_t(*)(uintptr_t,void*)>(0x10e9ee9c)(p.mesh,nullptr);
        p.roots[4]=pin(p.vertices);
        uint64_t count=p.vertices?m.value<uint64_t>(p.vertices+0x18):0;
        if(count<25||count>1024){capeRemove73(m);return false;}
        p.source.resize(count);
        if(!m.read(p.vertices+0x20,p.source.data(),count*sizeof(Point))){capeRemove73(m);return false;}
        p.material=capeFn<uintptr_t(*)(uintptr_t,void*)>(0x8d7c170)(renderer,nullptr);
        p.roots[2]=pin(p.material);
        bool rootsOk=capeParentRoot73!=0;
        for(auto root:p.roots)if(!root)rootsOk=false;
        if(!p.material||!rootsOk){capeRemove73(m);return false;}
        capeFn<void(*)(uintptr_t,uintptr_t,void*)>(0xeb20bd4)(p.material,shader,nullptr);
        capeFn<void(*)(uintptr_t,int,void*)>(0x8d7be10)(renderer,0,nullptr);
        capeFn<void(*)(uintptr_t,bool,void*)>(0x8d7be74)(renderer,false,nullptr);
        capeFn<void(*)(uintptr_t,uintptr_t,bool,void*)>(0x8e73858)(p.transform,parent,false,nullptr);
        Point zero{};
        capeFn<void(*)(uintptr_t,Point*,void*)>(0x8e727a8)(p.transform,&zero,nullptr);
        capeFn<void(*)(uintptr_t,Point*,void*)>(0x8e736c8)(p.transform,&capeScale73,nullptr);
        capeFn<void(*)(uintptr_t,CapeQuat73*,void*)>(0x8e735f8)(p.transform,&capeBind73,nullptr);
    }
    capeOwner73=player;capeOwnerId73=m.value<uint32_t>(player+Profile::EntityRuntime);
    __android_log_print(ANDROID_LOG_INFO,"SamsaraCape","Attached continuous cloth to chest bone, runtime=%u",capeOwnerId73);
    return true;
}
void capeTick(uintptr_t module){
    bool wanted,motion;int style;float length,width;
    {std::lock_guard<std::mutex> lock(capeMutex73);wanted=capeWanted73;motion=capeMotion73;style=capeStyle73;length=capeLength73;width=capeWidth73;}
    M m;
    if(!wanted){if(!capeParts73.empty()||capeParentRoot73)capeRemove73(m);return;}
    if(!module||base!=module||!ready)return;
    auto manager=world(m);
    if(name(m,manager)!="IGCKGGHDHKB")return;
    auto actor=player(m);
    uint32_t runtime=actor?m.value<uint32_t>(actor+Profile::EntityRuntime):0;
    if(!actor||!runtime){capeRemove73(m);return;}
    auto modelRoot=pointer(m,actor+Profile::EntityTransform);
    if(name(m,modelRoot)!="Transform"||!live(m,modelRoot)){capeRemove73(m);return;}
    if(actor!=capeOwner73||runtime!=capeOwnerId73||modelRoot!=capeModelRoot73||pointer(m,actor+0x70)!=capeAnimator73||
       pointer(m,capeAnimator73+0x10)!=capeAnimatorNative73||!live(m,capeParent73))capeRemove73(m);
    double time=now();
    if(capeParts73.empty()){
        if(time<capeRetry73)return;
        capeRetry73=time+3;
        if(!capeBuild73(m,actor)){__android_log_print(ANDROID_LOG_WARN,"SamsaraCape","Waiting for compatible chest bone, mesh or shader");return;}
    }
    Point at=capeWorldPosition73(m,modelRoot);
    float dt=capePreviousTime73?std::clamp(float(time-capePreviousTime73),.001f,.1f):1.f/30;
    float speed=std::hypot(std::hypot(at.x-capePrevious73.x,at.y-capePrevious73.y),at.z-capePrevious73.z)/dt;
    capePrevious73=at;capePreviousTime73=time;
    float desired=motion?std::clamp(speed*.025f,0.f,.22f):0;
    capeSwing73+=(desired-capeSwing73)*(1-std::exp(-7*dt));
    for(size_t part=0;part<capeParts73.size();part++){
        auto& p=capeParts73[part];
        if(!live(m,p.transform)||!live(m,p.mesh)){capeRemove73(m);return;}
        float len=capeFitLength73*length;
        float w=width>0?capeFitWidth73*width/.65f:capeFitWidth73;
        std::vector<Point> vertices;vertices.reserve(p.source.size());
        for(auto source:p.source){
            float u=std::clamp(source.x*.1f+.5f,0.f,1.f),v=std::clamp(.5f-source.z*.1f,0.f,1.f);
            if(part==1)u=.025f+(u-.5f)*.018f;
            if(part==2)u=.975f+(u-.5f)*.018f;
            if(part==3){v=.28f+v*.24f;u=.5f+(u-.5f)*.24f*std::max(0.f,1-std::abs(v-.4f)/.12f);}
            float wave=motion?std::sin(float(time)*2.6f-v*3.5f+u*.8f)*.014f*v*v:0;
            vertices.push_back({(u-.5f)*w*(.88f+.12f*v),-v*len*(.96f+.04f*(1-std::abs(u*2-1))),
                                -.12f-v*v*(.08f+capeSwing73)+wave-(part?.003f:0)});
        }
        if(!glowWrite73(p.vertices+0x20,vertices.data(),vertices.size()*sizeof(Point)))continue;
        capeFn<void(*)(uintptr_t,uintptr_t,void*)>(0x10e9eeac)(p.mesh,p.vertices,nullptr);
        CapeColor73 baseColor;
        switch(style){
            case 1:baseColor={.3f,.13f,.24f,1};break;
            case 2:baseColor={.28f,.045f,.07f,1};break;
            case 3:baseColor={.055f,.16f,.34f,1};break;
            default:baseColor={.09f,.065f,.18f,1};break;
        }
        CapeColor73 trim=style==1?CapeColor73{.94f,.66f,.78f,1}:style==3?CapeColor73{.61f,.83f,1,1}:CapeColor73{.86f,.72f,.39f,1};
        capeFn<void(*)(uintptr_t,CapeColor73,void*)>(0xeb20c3c)(p.material,part?trim:baseColor,nullptr);
    }
}
