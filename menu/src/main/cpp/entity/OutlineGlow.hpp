#pragma once
std::mutex glowMutex;
GlowOptions glowOptions;
std::string glowNotice;
std::atomic<bool> glowWanted{false},glowHasObjects{false},glowReset{true};
struct GlowLayer {
    uintptr_t object=0,renderer=0,mesh=0,material=0,vertices=0;
    uint32_t roots[5]{};
};
struct GlowMesh {
    uintptr_t source=0,sourceNative=0,shared=0,sharedNative=0,parent=0,rootBone=0;
    uint32_t sourceRoot=0,sharedRoot=0,bonesRoot=0,rootRoot=0;
    uint32_t runtime=0;
    std::vector<Point> vertices,normals;
    GlowLayer layers[3];
    float core=-1,halo=-1,strength=-1;
    int color=-1;
};
std::unordered_map<uintptr_t,GlowMesh> glowMeshes;
std::unordered_map<uintptr_t,double> glowRetry;
uintptr_t glowShader=0;
uint32_t glowShaderRoot=0;
bool glowBlocked=false;
const char* glowStage="source renderer";
double glowUpdated=0;
void glowError(const char* detail){
    __android_log_print(ANDROID_LOG_WARN,"SamsaraGlow","%s",detail);
    static double last=0;double now=seconds();
    if(now-last<10)return;last=now;
    std::lock_guard<std::mutex> lock(glowMutex);glowNotice=std::string("Entity glow: ")+detail;
}
void removeGlow(Memory& m,GlowMesh& glow){
    for(auto& layer:glow.layers){
        destroyOwned(m,layer.object,"GameObject");destroyOwned(m,layer.material,"Material");destroyOwned(m,layer.mesh,"Mesh");
        for(auto root:layer.roots)unpin(root);
    }
    unpin(glow.sourceRoot);unpin(glow.sharedRoot);unpin(glow.bonesRoot);unpin(glow.rootRoot);
    glow={};
}
void clearGlow(Memory& m){
    for(auto& pair:glowMeshes)removeGlow(m,pair.second);
    glowMeshes.clear();glowRetry.clear();glowHasObjects=false;
    unpin(glowShaderRoot);glowShaderRoot=0;glowShader=0;
}
bool glowCopy(Memory& m,uintptr_t source,void* destination,size_t bytes){
    auto* out=static_cast<unsigned char*>(destination);
    for(size_t offset=0;offset<bytes;offset+=32768){
        size_t size=std::min(size_t(32768),bytes-offset);
        if(!m.read(source+offset,out+offset,size))return false;
    }
    return true;
}
bool meshPoints(Memory& m,uintptr_t mesh,uintptr_t getter,std::vector<Point>& output){
    auto array=function<uintptr_t(*)(uintptr_t,void*)>(getter)(mesh,nullptr);auto root=pin(array);
    auto count=m.get<uint64_t>(array+0x18);bool ok=root&&count>=3&&count<=60000;
    if(ok){output.resize(count);ok=glowCopy(m,array+0x20,output.data(),count*sizeof(Point));}
    unpin(root);return ok;
}
struct BoneVector {uint32_t* data;uint32_t allocator=1,padding=0;uint64_t size,capacity;};
static_assert(sizeof(BoneVector)==32);
bool bindGlowBones(Memory& m,uintptr_t target,uintptr_t mesh,uintptr_t bones,uintptr_t sourceMesh){
    auto count=m.get<uint64_t>(bones+0x18),nativeMesh=m.ptr(sourceMesh+0x10);
    if(!count||count>512||m.get<uint64_t>(nativeMesh+0x90)!=count)return false;
    std::vector<uint32_t> hashes(count);std::vector<std::pair<uint32_t,uint32_t>> pairs;
    if(!glowCopy(m,m.ptr(nativeMesh+0x80),hashes.data(),count*4))return false;
    for(uint64_t i=0;i<count;i++){
        auto bone=m.ptr(bones+0x20+i*8);auto id=m.get<uint32_t>(m.ptr(bone+0x10)+8);
        if(!id)return false;pairs.emplace_back(hashes[i],id);
    }
    std::sort(pairs.begin(),pairs.end());std::vector<uint32_t> ids(count);
    for(size_t i=0;i<count;i++){
        if(i&&pairs[i].first==pairs[i-1].first)return false;
        hashes[i]=pairs[i].first;ids[i]=pairs[i].second;
    }
    BoneVector names{hashes.data(),1,0,count,count},transforms{ids.data(),1,0,count,count};
    return function<bool(*)(uintptr_t,uintptr_t,BoneVector*,BoneVector*)>(0x579ca94)
        (m.ptr(target+0x10),m.ptr(mesh+0x10),&names,&transforms);
}
void glowInteger(uintptr_t material,const char* property,int value){
    function<void(*)(uintptr_t,uintptr_t,int,void*)>(0x80e7ae8)(material,makeString(property),value,nullptr);
}
bool createGlow(Memory& m,uintptr_t source,uint32_t runtime,GlowMesh& glow){
    glowStage="source renderer/bones";
    glow.source=source;glow.sourceNative=m.ptr(source+0x10);glow.runtime=runtime;glow.sourceRoot=pin(source);
    glow.shared=function<uintptr_t(*)(uintptr_t,void*)>(0x8f4217c)(source,nullptr);
    glow.sharedNative=m.ptr(glow.shared+0x10);glow.sharedRoot=pin(glow.shared);
    glow.parent=function<uintptr_t(*)(uintptr_t)>(0x80e5930)(source);
    glow.rootBone=function<uintptr_t(*)(uintptr_t)>(0x8f42130)(source);if(!glow.rootBone)glow.rootBone=glow.parent;glow.rootRoot=pin(glow.rootBone);
    auto bones=function<uintptr_t(*)(uintptr_t)>(0x8f420b4)(source);glow.bonesRoot=pin(bones);
    if(!glow.sourceRoot||!glow.sharedRoot||!glow.sharedNative||!glow.bonesRoot||!glow.rootRoot||!m.ptr(glow.parent+0x10))return false;
    auto& baseLayer=glow.layers[0];
    glowStage="readable mesh vertices/normals";
    baseLayer.mesh=function<uintptr_t(*)(uintptr_t,void*)>(0x8ffeb20)(glow.shared,nullptr);baseLayer.roots[2]=pin(baseLayer.mesh);
    if(!baseLayer.mesh||!baseLayer.roots[2])return false;
    function<void(*)(uintptr_t,bool)>(0xc53a98c)(baseLayer.mesh,true);
    if(!meshPoints(m,baseLayer.mesh,0xc53adcc,glow.vertices)||!meshPoints(m,baseLayer.mesh,0xc53adec,glow.normals)||glow.vertices.size()!=glow.normals.size())return false;
    for(size_t i=0;i<glow.vertices.size();i++)if(!finite(glow.vertices[i])||!finite(glow.normals[i]))return false;
    auto type=function<uintptr_t(*)(uintptr_t)>(0x7d17d80)(source);
    for(int i=0;i<3;i++){
        glowStage="owned renderer creation";
        auto& layer=glow.layers[i];
        layer.object=function<uintptr_t(*)(int,void*)>(0x9577580)(4,nullptr);layer.roots[0]=pin(layer.object);
        if(!layer.object||!layer.roots[0])return false;
        auto component=[&](const char* name){return function<uintptr_t(*)(uintptr_t,uintptr_t,void*)>(0x9577678)(layer.object,makeString(name),nullptr);};
        auto originalRenderer=component("MeshRenderer");
        layer.material=function<uintptr_t(*)(uintptr_t,void*)>(0x8f036e0)(originalRenderer,nullptr);layer.roots[3]=pin(layer.material);
        destroyOwned(m,component("MeshCollider"),"MeshCollider");
        destroyOwned(m,originalRenderer,"MeshRenderer");destroyOwned(m,component("MeshFilter"),"MeshFilter");
        auto sourceObject=function<uintptr_t(*)(uintptr_t)>(0x80e5b50)(source);
        int sourceLayer=function<int(*)(uintptr_t)>(0x95779b8)(sourceObject);
        if(sourceLayer<0||sourceLayer>31)return false;
        function<void(*)(uintptr_t,int)>(0x95779d4)(layer.object,sourceLayer);
        auto transform=function<uintptr_t(*)(uintptr_t)>(0x95777e8)(layer.object);
        Point zero{},one{1,1,1};Quaternion identity{0,0,0,1};
        function<void(*)(uintptr_t,uintptr_t,bool)>(0x90023bc)(transform,glow.parent,false);
        function<void(*)(uintptr_t,Point*)>(0x900130c)(transform,&zero);
        function<void(*)(uintptr_t,Point*)>(0x900222c)(transform,&one);
        function<void(*)(uintptr_t,Quaternion*)>(0x900215c)(transform,&identity);
        layer.renderer=function<uintptr_t(*)(uintptr_t,uintptr_t)>(0x9577b28)(layer.object,type);layer.roots[1]=pin(layer.renderer);
        if(i){layer.mesh=function<uintptr_t(*)(uintptr_t,void*)>(0x8ffeb20)(baseLayer.mesh,nullptr);layer.roots[2]=pin(layer.mesh);}
        if(layer.mesh)function<void(*)(uintptr_t,bool)>(0xc53a98c)(layer.mesh,true);
        if(className(m,layer.renderer)!="SkinnedMeshRenderer"||className(m,layer.mesh)!="Mesh"||!layer.roots[1]||!layer.roots[2]||!layer.roots[3])return false;
        glowStage="native bone binding";
        if(!bindGlowBones(m,layer.renderer,layer.mesh,bones,glow.shared))return false;
        function<void(*)(uintptr_t,uintptr_t)>(0x8f42134)(layer.renderer,glow.rootBone);
        function<void(*)(uintptr_t,uintptr_t,void*)>(0x80e6734)(layer.material,glowShader,nullptr);
        glowStage="outline shader/material";
        for(const char* property:{"_Cull","_ZWrite","_ZTest","_SrcBlend","_DstBlend"}){
            if(!function<bool(*)(uintptr_t,uintptr_t,void*)>(0x80e72c8)(layer.material,makeString(property),nullptr)){
                glowBlocked=true;glowError("Required outline shader render-state property is missing");return false;
            }
        }
        glowInteger(layer.material,"_Cull",1);glowInteger(layer.material,"_ZWrite",0);glowInteger(layer.material,"_ZTest",4);
        glowInteger(layer.material,"_SrcBlend",5);glowInteger(layer.material,"_DstBlend",1);
        function<void(*)(uintptr_t,int,void*)>(0x80e7520)(layer.material,3002-i,nullptr);
        function<void(*)(uintptr_t,uintptr_t)>(0x8f0378c)(layer.renderer,layer.material);
        int submeshes=function<int(*)(uintptr_t)>(0xc53a9b8)(layer.mesh);
        glowStage="submesh materials";
        if(submeshes<1||submeshes>32)return false;
        if(submeshes>1){
            auto materials=function<uintptr_t(*)(uintptr_t)>(0x8f03940)(layer.renderer);
            auto materialArray=function<uintptr_t(*)(uintptr_t,uint64_t)>(0x43ca4f4)(m.ptr(materials),submeshes);auto materialRoot=pin(materialArray);
            if(!materialRoot)return false;
            std::vector<uintptr_t> repeated(submeshes,layer.material);
            memcpy(reinterpret_cast<void*>(materialArray+0x20),repeated.data(),repeated.size()*8);
            function<void(*)(uintptr_t,uintptr_t)>(0x8f0399c)(layer.renderer,materialArray);unpin(materialRoot);
        }
        function<void(*)(uintptr_t,int)>(0x8f03360)(layer.renderer,0);function<void(*)(uintptr_t,bool)>(0x8f033c4)(layer.renderer,false);
        layer.vertices=function<uintptr_t(*)(uintptr_t)>(0xc53adcc)(layer.mesh);layer.roots[4]=pin(layer.vertices);
        glowStage="vertex/color buffers";
        if(!layer.roots[4]||m.get<uint64_t>(layer.vertices+0x18)!=glow.vertices.size())return false;
        auto colors=function<uintptr_t(*)(uintptr_t)>(0xc53aea8)(layer.mesh);auto colorRoot=pin(colors);
        if(colorRoot&&m.get<uint64_t>(colors+0x18)!=glow.vertices.size()){
            auto replacement=function<uintptr_t(*)(uintptr_t,uint64_t)>(0x43ca4f4)(m.ptr(colors),glow.vertices.size());
            unpin(colorRoot);colors=replacement;colorRoot=pin(colors);
        }
        if(!colorRoot||m.get<uint64_t>(colors+0x18)!=glow.vertices.size()){unpin(colorRoot);return false;}
        {
            std::vector<Color> white(glow.vertices.size(),{1,1,1,1});
            memcpy(reinterpret_cast<void*>(colors+0x20),white.data(),white.size()*sizeof(Color));
            function<void(*)(uintptr_t,uintptr_t)>(0xc53aeb4)(layer.mesh,colors);
        }
        unpin(colorRoot);
    }
    return true;
}
void paintGlow(Memory& m,GlowMesh& glow,const GlowOptions& options,float pixelWorld,float height){
    auto core=glowBand(options,pixelWorld,height,0),halo=glowBand(options,pixelWorld,height,2);
    bool geometry=glow.core<0||std::abs(core.width-glow.core)>std::max(.0005f,glow.core*.08f)||std::abs(halo.width-glow.halo)>std::max(.001f,glow.halo*.08f);
    bool color=geometry||glow.color!=options.color||std::abs(glow.strength-options.strength)>.001f;
    Point scale{};function<void(*)(uintptr_t,Point*)>(0x9003c14)(glow.parent,&scale);
    if(!finite(scale)||std::min({std::abs(scale.x),std::abs(scale.y),std::abs(scale.z)})<.001f)return;
    Bounds bounds{};function<void(*)(uintptr_t,Bounds*)>(0x8f42468)(glow.source,&bounds);
    for(int i=0;i<3;i++){
        auto& layer=glow.layers[i];auto band=glowBand(options,pixelWorld,height,i);
        if(geometry){
            std::vector<Point> expanded(glow.vertices.size());
            for(size_t v=0;v<expanded.size();v++){
                auto p=glow.vertices[v],n=glow.normals[v];float length=std::hypot(std::hypot(n.x,n.y),n.z);
                if(length>.0001f){p.x+=n.x/length*band.width/std::abs(scale.x);p.y+=n.y/length*band.width/std::abs(scale.y);p.z+=n.z/length*band.width/std::abs(scale.z);}
                expanded[v]=p;
            }
            memcpy(reinterpret_cast<void*>(layer.vertices+0x20),expanded.data(),expanded.size()*sizeof(Point));
            function<void(*)(uintptr_t,uintptr_t)>(0xc53addc)(layer.mesh,layer.vertices);
            function<void(*)(uintptr_t)>(0xc53bf14)(layer.mesh);
        }
        Bounds expanded=bounds;
        expanded.extents.x+=halo.width/std::abs(scale.x);expanded.extents.y+=halo.width/std::abs(scale.y);expanded.extents.z+=halo.width/std::abs(scale.z);
        function<void(*)(uintptr_t,Bounds*)>(0x8f424f4)(layer.renderer,&expanded);
        if(color){auto rgb=glowTint(options.color);Color tint{rgb.x*1.9f,rgb.y*1.9f,rgb.z*1.9f,band.alpha};function<void(*)(uintptr_t,Color,void*)>(0x80e679c)(layer.material,tint,nullptr);}
    }
    int shapes=function<int(*)(uintptr_t)>(0xc53a93c)(glow.shared);
    for(int shape=0;shape<std::min(shapes,64);shape++){
        float weight=function<float(*)(uintptr_t,int)>(0x8f42360)(glow.source,shape);
        if(!std::isfinite(weight))continue;
        for(auto& layer:glow.layers)function<void(*)(uintptr_t,int,float)>(0x8f423a0)(layer.renderer,shape,weight);
    }
    if(geometry){glow.core=core.width;glow.halo=halo.width;}glow.color=options.color;glow.strength=options.strength;
}
struct GlowCandidate {uintptr_t renderer,shared;uint32_t runtime;float distance,depth,height,volume;bool self;};
void updateGlow(uintptr_t manager){
    Memory m;GlowOptions options;
    {std::lock_guard<std::mutex> lock(glowMutex);options=glowOptions;}
    if(glowReset.exchange(false)){clearGlow(m);glowBlocked=false;}
    if(!options.enabled){if(!glowMeshes.empty()||glowShaderRoot)clearGlow(m);return;}
    double now=seconds();if(now-glowUpdated<.05)return;glowUpdated=now;
    if(glowBlocked)return;
    if(className(m,manager)!="LFEMMJADHPE"){clearGlow(m);return;}
    auto player=function<uintptr_t(*)(void*)>(0xabac65c)(nullptr);
    auto camera=function<void*(*)()>(0xc806d20)();
    if(className(m,player)!="PECHLEKMHDF"||!camera||className(m,reinterpret_cast<uintptr_t>(camera))!="Camera"||!m.ptr(reinterpret_cast<uintptr_t>(camera)+0x10)){clearGlow(m);return;}
    if(!glowShader){
        if(m.get<uint32_t>(base+0x579ca94)!=0xd10483ff){glowBlocked=true;glowError("Bone binding ABI does not match");return;}
        glowShader=function<uintptr_t(*)(uintptr_t,void*)>(0x9dd6348)(makeString("Hidden/Internal-Colored"),nullptr);
        glowShaderRoot=pin(glowShader);
        if(!glowShader||!glowShaderRoot){glowBlocked=true;glowError("Hidden/Internal-Colored shader is unavailable");return;}
    }
    auto position=function<Point(*)(void*,void*)>(0x9547ae8);
    Point origin=position(reinterpret_cast<void*>(player),nullptr);Viewport viewport{};
    function<void(*)(void*,Viewport*)>(0xc805b24)(camera,&viewport);
    float fov=function<float(*)(void*)>(0xc8055f4)(camera);
    if(!finite(origin)||!std::isfinite(fov)||fov<10||fov>150||viewport.h<=0){clearGlow(m);return;}
    auto list=m.ptr(manager+0x180),array=m.ptr(list+0x10);int count=m.get<int>(list+0x18);
    if(!array||count<0||count>8192||uint64_t(count)>m.get<uint64_t>(array+0x18)){clearGlow(m);return;}
    std::vector<GlowCandidate> candidates;
    for(int i=0;i<count;i++){
        auto entity=m.ptr(array+0x20+i*8);auto cls=className(m,entity);bool self=entity==(player&0x00ffffffffffffffULL),character=cls=="PECHLEKMHDF";
        if(character?(!options.characters||(self&&!options.self)):(cls!="GHADAKGCNPJ"||!options.monsters))continue;
        auto runtime=m.get<uint32_t>(entity+0x3f4);if(!runtime)continue;
        auto at=position(reinterpret_cast<void*>(entity),nullptr);float distance=std::hypot(std::hypot(at.x-origin.x,at.y-origin.y),at.z-origin.z);
        if(!finite(at)||!std::isfinite(distance)||distance>options.range)continue;
        auto visual=m.ptr(entity+0x320),renderers=m.ptr(visual+0x68);auto parts=m.get<uint64_t>(renderers+0x18);
        if(!renderers||parts>128)continue;
        for(uint64_t part=0;part<parts;part++){
            auto renderer=m.ptr(renderers+0x20+part*8);
            if(className(m,renderer)!="SkinnedMeshRenderer"||!m.ptr(renderer+0x10)||!function<bool(*)(uintptr_t)>(0x8f03330)(renderer))continue;
            Bounds bounds{};function<void(*)(uintptr_t,Bounds*)>(0x8f03004)(renderer,&bounds);
            if(!finite(bounds.center)||!finite(bounds.extents)||bounds.extents.y<=0||bounds.extents.y>60)continue;
            Point projected{};function<void(*)(void*,Point*,bool,Point*)>(0xc8068fc)(camera,&bounds.center,false,&projected);
            if(!finite(projected)||projected.z<=.2f||projected.x<-.25f||projected.x>1.25f||projected.y<-.25f||projected.y>1.25f)continue;
            auto mesh=function<uintptr_t(*)(uintptr_t)>(0x8f4217c)(renderer);
            if(!mesh||!m.ptr(mesh+0x10))continue;
            candidates.push_back({renderer,mesh,runtime,distance,projected.z,bounds.extents.y*2,
                                  bounds.extents.x*bounds.extents.y*bounds.extents.z,self});
        }
    }
    std::sort(candidates.begin(),candidates.end(),[](const auto& a,const auto& b){if(a.self!=b.self)return a.self;if(std::abs(a.distance-b.distance)>.01f)return a.distance<b.distance;return a.volume>b.volume;});
    std::unordered_set<uintptr_t> desired;std::unordered_map<uint32_t,int> actors;
    int budget=2;size_t vertices=0;
    for(const auto& candidate:candidates){
        auto actor=actors.find(candidate.runtime);
        if(actor==actors.end()){if(int(actors.size())>=options.limit)continue;actors.emplace(candidate.runtime,0);}
        if(actors[candidate.runtime]>=4)continue;actors[candidate.runtime]++;
        auto found=glowMeshes.find(candidate.renderer);
        if(found!=glowMeshes.end()&&(found->second.shared!=candidate.shared||found->second.sourceNative!=m.ptr(candidate.renderer+0x10)||found->second.runtime!=candidate.runtime)){
            removeGlow(m,found->second);glowMeshes.erase(found);found=glowMeshes.end();
        }
        if(found==glowMeshes.end()){
            if(!budget||now<glowRetry[candidate.renderer])continue;budget--;
            GlowMesh mesh;
            bool created=false;
            try{created=createGlow(m,candidate.renderer,candidate.runtime,mesh);}catch(...){__android_log_print(ANDROID_LOG_WARN,"SamsaraGlow","Unable to prepare an owned outline mesh");}
            if(!created){removeGlow(m,mesh);glowRetry[candidate.renderer]=now+3;glowError(glowStage);if(glowBlocked)break;continue;}
            found=glowMeshes.emplace(candidate.renderer,std::move(mesh)).first;
        }
        if(vertices+found->second.vertices.size()>180000)continue;
        vertices+=found->second.vertices.size();desired.insert(candidate.renderer);
        float pixelWorld=2*candidate.depth*std::tan(fov*.00872664626f)/std::max(128.f,options.height*viewport.h);
        try{paintGlow(m,found->second,options,pixelWorld,candidate.height);}catch(...){desired.erase(candidate.renderer);glowRetry[candidate.renderer]=now+3;}
    }
    for(auto it=glowMeshes.begin();it!=glowMeshes.end();){if(!desired.count(it->first)){removeGlow(m,it->second);it=glowMeshes.erase(it);}else ++it;}
    glowHasObjects=!glowMeshes.empty();
    static double reported=0;
    if(now-reported>10){reported=now;__android_log_print(ANDROID_LOG_INFO,"SamsaraGlow","candidates=%zu active=%zu range=%.0f width=%.1f radius=%.1f",candidates.size(),glowMeshes.size(),options.range,options.width,options.radius);}
}
