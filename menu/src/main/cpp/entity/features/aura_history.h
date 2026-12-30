#pragma once
#include <cstdint>
#include <map>

namespace AuraOptions {
class History {
    struct Hit { uintptr_t entity; uint64_t time; };
    std::map<uint32_t, Hit> hits;
    uintptr_t scene = 0, actor = 0;
    bool loop = true;
public:
    void clear() { hits.clear(); scene = actor = 0; }
    void context(uintptr_t nextScene, uintptr_t nextActor, bool nextLoop) {
        if (scene != nextScene || actor != nextActor || loop != nextLoop) hits.clear();
        scene = nextScene; actor = nextActor; loop = nextLoop;
    }
    bool due(uint32_t id, uintptr_t entity, uint64_t now, uint64_t interval) const {
        auto found = hits.find(id);
        return found == hits.end() || found->second.entity != entity ||
               (loop && now >= found->second.time && now - found->second.time >= interval);
    }
    void submitted(uint32_t id, uintptr_t entity, uint64_t now) { hits[id] = {entity, now}; }
    template<class Predicate> void prune(Predicate stillInside) {
        for (auto it = hits.begin(); it != hits.end();) {
            if (!stillInside(it->first, it->second.entity)) it = hits.erase(it);
            else ++it;
        }
    }
};
}
