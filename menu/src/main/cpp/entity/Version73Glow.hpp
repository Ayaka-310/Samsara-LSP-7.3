#pragma once
// Included from Version73.cpp inside namespace Version73 after the anonymous namespace.
struct GlowRecord73 {
    uintptr_t renderer=0, mesh=0, copy=0, materialsArray=0, material=0;
    uint32_t rootMesh=0, rootCopy=0, rootArray=0, rootMaterial=0;
};
struct GlowColor73 {float r=1,g=1,b=1,a=1;};
std::mutex glowMutex73;
EntityDrawing::GlowOptions glowOptions73;
bool glowEnabled73=false, glowDirty73=true;
std::unordered_map<uintptr_t,GlowRecord73> glowRecords73;
double glowNext73=0;
std::string glowNotice73;

bool glowWrite73(uintptr_t at,const void* data,size_t size){
    auto address=ConfigSearch::Memory::address(at);
    if(address<65536||address>=(1ULL<<48)||!size||size>65536||address+size<address)return false;
    iovec local{const_cast<void*>(data),size},remote{reinterpret_cast<void*>(address),size};
    return process_vm_writev(getpid(),&local,1,&remote,1,0)==ssize_t(size);
}
template<class F>F glowFn(uintptr_t rva){return reinterpret_cast<F>(base+rva);}
void glowNotice73Set(const char* detail){
    std::lock_guard<std::mutex> lock(glowMutex73);
    glowNotice73=std::string("Entity glow: ")+detail;
}
void glowConfigure(const EntityDrawing::GlowOptions& options){
    std::lock_guard<std::mutex> lock(glowMutex73);
    auto o=EntityDrawing::sanitizeGlow(options);
    bool same=o.enabled==glowOptions73.enabled&&o.color==glowOptions73.color&&o.width==glowOptions73.width&&
        o.radius==glowOptions73.radius&&o.strength==glowOptions73.strength&&o.range==glowOptions73.range&&
        o.limit==glowOptions73.limit&&o.characters==glowOptions73.characters&&o.monsters==glowOptions73.monsters&&o.self==glowOptions73.self;
    glowOptions73=o;glowEnabled73=o.enabled;
    if(!same){glowDirty73=true;glowNext73=0;}
}
std::string takeGlowNotice(){
    std::lock_guard<std::mutex> lock(glowMutex73);
    std::string result;result.swap(glowNotice73);return result;
}
void glowRestore73(M& m,GlowRecord73& record){
    if(record.renderer&&live(m,record.renderer)){
        if(record.mesh&&live(m,record.mesh))glowFn<void(*)(uintptr_t,uintptr_t,void*)>(0x8dba388)(record.renderer,record.mesh,nullptr);
        if(record.materialsArray&&live(m,record.materialsArray))glowFn<void(*)(uintptr_t,uintptr_t,void*)>(0x8d7c42c)(record.renderer,record.materialsArray,nullptr);
    }
    if(record.copy&&live(m,record.copy))glowFn<void(*)(uintptr_t,void*)>(0x8e6f994)(record.copy,nullptr);
    if(record.material&&live(m,record.material))glowFn<void(*)(uintptr_t,void*)>(0x8e6f994)(record.material,nullptr);
    unpin(record.rootMesh);unpin(record.rootCopy);unpin(record.rootArray);unpin(record.rootMaterial);
    record={};
}
void glowClear73(M& m){
    for(auto& pair:glowRecords73)glowRestore73(m,pair.second);
    glowRecords73.clear();
}
bool glowCreate73(M& m,uintptr_t renderer,GlowRecord73& record,const EntityDrawing::GlowOptions& options){
    auto mesh=glowFn<uintptr_t(*)(uintptr_t,void*)>(0x8dba1a8)(renderer,nullptr);
    if(!mesh||!live(m,mesh))return false;
    auto array=glowFn<uintptr_t(*)(uintptr_t,void*)>(0x8d7c3d0)(renderer,nullptr);
    record.renderer=renderer;record.mesh=mesh;record.rootMesh=pin(mesh);
    if(array){record.materialsArray=array;record.rootArray=pin(array);}
    auto copy=glowFn<uintptr_t(*)(uintptr_t,void*)>(0x8e6ffa8)(mesh,nullptr);
    if(!copy||!live(m,copy))return false;
    record.copy=copy;record.rootCopy=pin(copy);
    glowFn<void(*)(uintptr_t,bool,void*)>(0x10e9eabc)(copy,true,nullptr);
    auto vertices=glowFn<uintptr_t(*)(uintptr_t,void*)>(0x10e9ee9c)(copy,nullptr);
    auto normals=glowFn<uintptr_t(*)(uintptr_t,void*)>(0x10e9eebc)(copy,nullptr);
    uint64_t vertexCount=vertices?m.value<uint64_t>(vertices+0x18):0;
    uint64_t normalCount=normals?m.value<uint64_t>(normals+0x18):0;
    if(!vertexCount||vertexCount!=normalCount||vertexCount>200000)return false;
    std::vector<Point> points(vertexCount),directions(vertexCount);
    if(!m.read(vertices+0x20,points.data(),vertexCount*sizeof(Point))||!m.read(normals+0x20,directions.data(),vertexCount*sizeof(Point)))return false;
    float scale=1.f;
    auto transform=glowFn<uintptr_t(*)(uintptr_t,void*)>(0xeb1fdd0)(renderer,nullptr);
    if(transform){
        Point lossy{};glowFn<void(*)(uintptr_t,Point*,void*)>(0x8e7501c)(transform,&lossy,nullptr);
        float mean=(std::abs(lossy.x)+std::abs(lossy.y)+std::abs(lossy.z))/3.f;
        if(std::isfinite(mean)&&mean>.001f)scale=mean;
    }
    float width=std::clamp(0.02f*options.width/scale,0.0005f,1.f);
    for(size_t i=0;i<points.size();i++){
        auto n=directions[i];float length=std::hypot(std::hypot(n.x,n.y),n.z);
        if(length>1e-4f){points[i].x+=n.x/length*width;points[i].y+=n.y/length*width;points[i].z+=n.z/length*width;}
    }
    if(!glowWrite73(vertices+0x20,points.data(),points.size()*sizeof(Point)))return false;
    glowFn<void(*)(uintptr_t,uintptr_t,void*)>(0x10e9eeac)(copy,vertices,nullptr);
    glowFn<void(*)(uintptr_t,void*)>(0x10ea0078)(copy,nullptr);
    auto material=glowFn<uintptr_t(*)(uintptr_t,void*)>(0x8d7c170)(renderer,nullptr);
    if(!material||!live(m,material))return false;
    record.material=material;record.rootMaterial=pin(material);
    auto shaderName=text("Hidden/Internal-Colored");uint32_t shaderRoot=pin(shaderName);
    auto shader=glowFn<uintptr_t(*)(uintptr_t,void*)>(0x90cb2ec)(shaderName,nullptr);
    unpin(shaderRoot);
    if(!shader||!live(m,shader))return false;
    glowFn<void(*)(uintptr_t,uintptr_t,void*)>(0xeb20bd4)(material,shader,nullptr);
    struct Property {const char* name;int value;};
    const Property properties[]={{"_Cull",1},{"_ZWrite",0},{"_ZTest",4},{"_SrcBlend",5},{"_DstBlend",1}};
    for(const auto& property:properties){
        auto name=text(property.name);uint32_t root=pin(name);
        bool ok=glowFn<bool(*)(uintptr_t,uintptr_t,void*)>(0xeb21768)(material,name,nullptr);
        if(ok)glowFn<void(*)(uintptr_t,uintptr_t,int,void*)>(0xeb21f88)(material,name,property.value,nullptr);
        unpin(root);
        if(!ok)return false;
    }
    glowFn<void(*)(uintptr_t,int,void*)>(0xeb219c0)(material,3002,nullptr);
    auto tint=EntityDrawing::glowTint(options.color);
    float strength=std::clamp(options.strength,.2f,2.f);
    GlowColor73 color{std::min(1.f,tint.x*1.9f),std::min(1.f,tint.y*1.9f),std::min(1.f,tint.z*1.9f),std::min(.95f,.85f*strength)};
    glowFn<void(*)(uintptr_t,GlowColor73,void*)>(0xeb20c3c)(material,color,nullptr);
    glowFn<void(*)(uintptr_t,uintptr_t,void*)>(0x8dba388)(renderer,copy,nullptr);
    return true;
}
void glowTick(uintptr_t module){
    EntityDrawing::GlowOptions options;bool enabled=false;
    {std::lock_guard<std::mutex> lock(glowMutex73);options=glowOptions73;enabled=glowEnabled73;}
    M m;
    if(!enabled){if(!glowRecords73.empty())glowClear73(m);return;}
    if(!module||base!=module||!ready)return;
    double time=now();if(time<glowNext73)return;glowNext73=time+.05;
    if(glowDirty73){glowClear73(m);glowDirty73=false;}
    auto manager=world(m);
    if(name(m,manager)!="IGCKGGHDHKB"){glowClear73(m);return;}
    auto actor=player(m);if(!actor){glowClear73(m);return;}
    if(!has({Profile::EntityType,Profile::Pin,Profile::Unpin})){glowClear73(m);return;}
    Point origin;if(!position(m,actor,origin)){glowClear73(m);return;}
    auto dictionary=pointer(m,manager+Profile::EntityDictionary);
    auto entries=pointer(m,dictionary+Profile::dictionaryEntries);
    uint64_t capacity=entries?m.value<uint64_t>(entries+0x18):0;
    if(!entries||capacity>65536){glowClear73(m);return;}
    struct Candidate {float distance;uintptr_t object;};
    std::vector<Candidate> candidates;
    for(uint64_t i=0;i<capacity;i++){
        auto entry=entries+0x20+i*24;
        if(m.value<int>(entry)<0)continue;
        auto object=pointer(m,entry+16);
        if(!object||!live(m,object))continue;
        if(m.value<uint32_t>(entry+8)!=m.value<uint32_t>(object+Profile::EntityRuntime))continue;
        int kind=fn<int(*)(uintptr_t,void*)>(Profile::EntityType)(object,nullptr);
        bool self=object==actor,character=kind==1||self,monster=kind==2;
        if(character){if(!options.characters||(self&&!options.self))continue;}
        else if(monster){if(!options.monsters)continue;}
        else continue;
        Point at;if(!position(m,object,at))continue;
        float distance=std::hypot(std::hypot(at.x-origin.x,at.y-origin.y),at.z-origin.z);
        if(!std::isfinite(distance)||distance>options.range)continue;
        candidates.push_back({distance,object});
    }
    std::sort(candidates.begin(),candidates.end(),[](const Candidate& a,const Candidate& b){return a.distance<b.distance;});
    if(candidates.size()>size_t(options.limit))candidates.resize(size_t(options.limit));
    std::unordered_set<uintptr_t> desired;std::vector<uintptr_t> pending;
    for(auto& candidate:candidates){
        auto visual=pointer(m,candidate.object+0x2f0);
        if(name(m,visual)!="MonoVisualEntityTool")continue;
        auto renderers=pointer(m,visual+0x68);
        uint64_t count=renderers?m.value<uint64_t>(renderers+0x18):0;
        if(!renderers||count>64)continue;
        for(uint64_t j=0;j<count;j++){
            auto renderer=pointer(m,renderers+0x20+j*8);
            if(!renderer||!live(m,renderer)||name(m,renderer)!="SkinnedMeshRenderer")continue;
            desired.insert(renderer);
            if(glowRecords73.find(renderer)==glowRecords73.end())pending.push_back(renderer);
        }
    }
    for(auto it=glowRecords73.begin();it!=glowRecords73.end();){
        if(!desired.count(it->first)||!live(m,it->second.renderer)){glowRestore73(m,it->second);it=glowRecords73.erase(it);}
        else ++it;
    }
    int budget=3;
    for(auto renderer:pending){
        if(budget<=0)break;budget--;
        GlowRecord73 record;
        if(glowCreate73(m,renderer,record,options))glowRecords73.emplace(renderer,record);
        else{glowRestore73(m,record);glowNotice73Set("unable to prepare outline mesh");}
    }
}
