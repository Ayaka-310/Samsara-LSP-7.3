#pragma once
#include "native_pickup_request.h"
#include <algorithm>
#include <cstdint>
#include <map>
#include <tuple>
#include <vector>

namespace SilentPickup {
inline constexpr float radius = 30.f;
inline constexpr uint64_t intervalMs = 50;
inline constexpr uint64_t replyWaitMs = 750;
inline constexpr uint64_t settleMs = 250;
inline constexpr unsigned maxAttempts = 3;

struct Entity {
    uint32_t id = 0, config = 0;
    uintptr_t address = 0;
    float x = 0, y = 0, z = 0;
};
using Key = std::tuple<uint32_t, uint32_t, uintptr_t>;
inline Key key(const Entity& item) {
    return {item.id, item.config, item.address & uintptr_t(0x00ffffffffffffffULL)};
}
inline bool nearby(const Entity& item, const float* center, float distance = radius) {
    return NativePickupRequest::within(item.x, item.y, item.z, center[0], center[1], center[2], distance);
}

enum class Result { Waiting, Cleared, Empty, PacketTimeout, Unconfirmed };
struct Attempt {
    Entity entity;
    unsigned calls = 0;
    uint64_t sent = 0, disappearedAt = 0;
    bool disappeared = false;
};

// Only observed entity identities are remembered. An imported coordinate alone
// never proves that an object exists, has loaded, or has reached the inventory.
class Route {
public:
    std::map<Key, Attempt> attempts;
    unsigned disappearedCount = 0;

    void reset() {
        attempts.clear();
        disappearedCount = 0;
        lastCall = 0;
        hasLastCall = false;
        pointKeys.clear();
    }

    void begin(uint64_t time, uint64_t wait, const float* center, float distance) {
        started = time;
        loadWait = wait;
        limit = time + std::max<uint64_t>(wait, 30000);
        std::copy(center, center + 3, position);
        pointRadius = distance;
        hasPacket = sawEntities = empty = false;
        pointKeys.clear();
    }

    void packet(uint64_t time) {
        if (!hasPacket) {
            hasPacket = true;
            packetAt = time;
        }
    }

    template<class Alive> void refresh(uint64_t time, Alive alive) {
        for (auto& entry : attempts) {
            auto& attempt = entry.second;
            if (!attempt.disappeared && !alive(attempt.entity)) {
                attempt.disappeared = true;
                attempt.disappearedAt = time;
                ++disappearedCount;
            }
        }
    }

    // A recent disappearance near the coordinate permits an early skip only
    // after a stable snapshot proves that its entire 30 m neighborhood is empty.
    // Unknown coordinates, rejected calls, and nearby live/new identities cannot skip.
    bool canSkip(uint64_t time, const float* center, const std::vector<Entity>& live) const {
        if (std::any_of(live.begin(), live.end(), [&](const auto& item) { return nearby(item, center); })) {
            return false;
        }
        return std::any_of(attempts.begin(), attempts.end(), [&](const auto& entry) {
            const auto& attempt = entry.second;
            return attempt.disappeared && time >= attempt.disappearedAt &&
                   time - attempt.disappearedAt <= 10000 && nearby(attempt.entity, center, 4.f);
        });
    }

    Result poll(uint64_t time, const std::vector<Entity>& live) {
        ready = false;
        if (!hasPacket) {
            return time - started >= loadWait ? Result::PacketTimeout : Result::Waiting;
        }
        bool candidates = false, actionable = false, pending = false, unresolved = false;
        double nearest = 0;
        const bool due = time - packetAt >= settleMs &&
                         (!hasLastCall || time - lastCall >= intervalMs);
        for (const auto& item : live) {
            if (!nearby(item, position, pointRadius)) {
                continue;
            }
            candidates = sawEntities = true;
            const auto found = attempts.find(key(item));
            const bool unseen = found == attempts.end();
            const auto* attempt = unseen ? nullptr : &found->second;
            const bool waiting = attempt && !attempt->disappeared && time - attempt->sent < replyWaitMs;
            pending |= waiting;
            const bool retry = unseen || (!attempt->disappeared && attempt->calls < maxAttempts);
            actionable |= retry;
            if (!due || waiting || !retry) {
                continue;
            }
            const double dx = double(item.x) - position[0], dy = double(item.y) - position[1],
                         dz = double(item.z) - position[2], distance = dx * dx + dy * dy + dz * dz;
            // New targets are drained before retrying an unanswered one.
            if (!ready || (unseen && !chosenUnseen) || (unseen == chosenUnseen && distance < nearest)) {
                ready = true;
                chosen = item;
                chosenUnseen = unseen;
                nearest = distance;
            }
        }
        for (const auto& item : pointKeys) {
            const auto& attempt = attempts.at(item);
            pending |= !attempt.disappeared && time - attempt.sent < replyWaitMs;
            unresolved |= !attempt.disappeared;
        }
        if (time >= limit) {
            ready = false;
            return Result::Unconfirmed;
        }
        if (!candidates && !pending) {
            if (!empty) {
                empty = true;
                emptyAt = time;
            }
            if (time - emptyAt >= settleMs && time - packetAt >= settleMs &&
                (sawEntities || time - packetAt >= loadWait)) {
                return unresolved ? Result::Unconfirmed : sawEntities ? Result::Cleared : Result::Empty;
            }
        } else {
            empty = false;
        }
        if (candidates && !actionable && !pending) {
            return Result::Unconfirmed;
        }
        return Result::Waiting;
    }

    bool next(Entity& item) const {
        if (ready) {
            item = chosen;
        }
        return ready;
    }

    void sent(const Entity& item, uint64_t time) {
        const auto identity = key(item);
        auto& attempt = attempts[identity];
        attempt.entity = item;
        ++attempt.calls;
        attempt.sent = lastCall = time;
        hasLastCall = true;
        if (std::find(pointKeys.begin(), pointKeys.end(), identity) == pointKeys.end()) {
            pointKeys.push_back(identity);
        }
        ready = false;
    }

private:
    uint64_t started = 0, loadWait = 0, limit = 0, packetAt = 0, emptyAt = 0, lastCall = 0;
    float position[3]{}, pointRadius = radius;
    bool hasPacket = false, hasLastCall = false, sawEntities = false, empty = false;
    bool ready = false, chosenUnseen = false;
    Entity chosen;
    std::vector<Key> pointKeys;
};
} // namespace SilentPickup
