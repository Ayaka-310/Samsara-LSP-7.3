#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace AuraTarget {
using Clock = std::chrono::steady_clock;

struct View {
    uint32_t runtime = 0, config = 0;
    float distance = 0, health = 0, maximum = 0;
    std::string resource, fallback;
    int aura = 0;
    Clock::time_point sampled{}, selectedAt{};

    bool valid() const {
        return runtime && std::isfinite(distance) && distance >= 0 && std::isfinite(health) &&
               health > 0 && std::isfinite(maximum) && maximum > 0;
    }

    float fraction() const {
        return maximum > 0 ? std::clamp(health / maximum, 0.f, 1.f) : 0.f;
    }
};

struct Candidate {
    uintptr_t entity = 0;
    uint32_t runtime = 0, config = 0;
    float distance = 0;
};

class AttackSelection {
    struct Entry {Candidate candidate;View identity;Clock::time_point selectedAt;};
    uintptr_t scene=0,actor=0;
    std::vector<Entry> selected;
  public:
    void clear(){selected.clear();}
    void beginBatch(){clear();}
    void context(uintptr_t nextScene,uintptr_t nextActor){if(scene!=nextScene||actor!=nextActor)clear();scene=nextScene;actor=nextActor;}
    void remove(uintptr_t entity,uint32_t runtime){selected.erase(std::remove_if(selected.begin(),selected.end(),[&](const Entry& e){return e.candidate.entity==entity&&e.candidate.runtime==runtime;}),selected.end());}
    void submitted(Candidate target){
        if(!target.entity||!target.runtime)return;
        auto found=std::find_if(selected.begin(),selected.end(),[&](const Entry& e){return e.candidate.entity==target.entity&&e.candidate.runtime==target.runtime&&e.candidate.config==target.config;});
        if(found!=selected.end()){found->candidate=target;found->selectedAt=Clock::now();}
        else selected.push_back({target,{},Clock::now()});
    }
    template<class Read> std::vector<View> refresh(const std::vector<Candidate>& live,Read read){
        std::vector<View> result;
        for(auto it=selected.begin();it!=selected.end();){
            const auto& c=it->candidate;
            auto found=std::find_if(live.begin(),live.end(),[&](const Candidate& value){return value.entity==c.entity&&value.runtime==c.runtime&&value.config==c.config;});
            if(found==live.end()){it=selected.erase(it);continue;}
            auto view=read(*found,it->identity.valid()?&it->identity:nullptr);
            if(!view.valid()||view.runtime!=found->runtime||view.config!=found->config){it=selected.erase(it);continue;}
            view.selectedAt=it->selectedAt;it->identity=view;result.push_back(std::move(view));++it;
        }
        return result;
    }
};
inline std::mutex mutex;
inline std::vector<View> slots[2];
inline void publish(int aura,std::vector<View> values){
    if(aura<0||aura>1)return;
    auto now=Clock::now();for(auto& value:values){value.aura=aura;value.sampled=now;}
    std::lock_guard<std::mutex> lock(mutex);slots[aura]=std::move(values);
}
inline void clear(int aura){publish(aura,{});}
inline std::vector<View> snapshot(bool first,bool second,Clock::time_point now=Clock::now()){
    std::lock_guard<std::mutex> lock(mutex);std::vector<View> result;
    for(int i=0;i<2;++i){
        if(!(i?second:first))continue;
        for(const auto& v:slots[i]){
            if(!v.valid()||v.selectedAt==Clock::time_point{}||now<v.sampled||now-v.sampled>std::chrono::milliseconds(600))continue;
            auto found=std::find_if(result.begin(),result.end(),[&](const View& other){return other.runtime==v.runtime&&other.config==v.config;});
            if(found==result.end())result.push_back(v);else if(v.selectedAt>found->selectedAt)*found=v;
        }
    }
    std::sort(result.begin(),result.end(),[](const View& a,const View& b){return a.runtime!=b.runtime?a.runtime<b.runtime:a.config<b.config;});
    return result;
}
inline std::vector<View> page(const std::vector<View>& values,double elapsed){
    if(values.size()<=3)return values;
    size_t offset=std::isfinite(elapsed)&&elapsed>0?size_t(std::fmod(std::floor(elapsed/2.5),double(values.size())))*3%values.size():0;
    return {values[offset],values[(offset+1)%values.size()],values[(offset+2)%values.size()]};
}
} // namespace AuraTarget
