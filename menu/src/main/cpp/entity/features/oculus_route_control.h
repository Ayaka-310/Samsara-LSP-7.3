#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cmath>
#include <string>

namespace OculusRouteControl {
inline constexpr float scanRadius = 30.f;
inline constexpr uint64_t scanIntervalMs = 100;
inline constexpr uint64_t emptyRecheckMs = 0;
inline constexpr uint64_t minimumWaitMs = 8000;
inline constexpr uint64_t positionSettleMs = 300;

inline uint64_t waitBudget(uint64_t configured) {
    return std::max(configured, minimumWaitMs);
}

inline bool nearby(const float* center, const float* position) {
    double distance = 0;
    for (unsigned axis = 0; axis < 3; ++axis) {
        const double delta = double(position[axis]) - center[axis];
        if (!std::isfinite(delta)) {
            return false;
        }
        distance += delta * delta;
    }
    return distance <= double(scanRadius) * scanRadius;
}

struct Probe {
    bool packetSeen = false;
    uint64_t packetAt = 0, nextSnapshot = 0;
    uint64_t emptyGrace = emptyRecheckMs;
    unsigned snapshots = 0, loaded = 0, nearbyCount = 0;

    void reset() {
        *this = {};
    }

    void packet(uint64_t time) {
        if (!packetSeen) {
            packetSeen = true;
            packetAt = time;
        }
    }

    bool due(uint64_t time) const {
        return packetSeen && time >= nextSnapshot;
    }

    void observed(uint64_t time, unsigned total, unsigned nearbyItems) {
        ++snapshots;
        loaded = total;
        nearbyCount = nearbyItems;
        nextSnapshot = time + scanIntervalMs;
    }

    bool emptyChecked(uint64_t time) const {
        return packetSeen && snapshots >= 1 && time >= packetAt && time - packetAt >= emptyGrace;
    }
};

enum class Action { None, Teleport, Skip, Resume };

struct Decision {
    bool waiting = false, batch = false;
    uint64_t revision = 0;
    float position[3]{};
    std::string reason;
    Action requested = Action::None;
    bool targetValid = false, fresh = false;

    void refresh(const float* xyz) {
        bool changed = !targetValid;
        for (unsigned axis = 0; axis < 3; ++axis)
            changed |= position[axis] != xyz[axis];
        if (changed) {
            std::copy(xyz, xyz + 3, position);
            targetValid = true;
            fresh = true;
            ++revision;
        }
    }

    void clear() {
        waiting = false;
        requested = Action::None;
        reason.clear();
        ++revision;
    }

    void pause(bool isBatch, const float* xyz, const char* message) {
        clear();
        batch = isBatch;
        refresh(xyz);
        reason = message;
        waiting = true;
    }

    bool request(uint64_t observedRevision, Action action) {
        if (observedRevision != revision || requested != Action::None || action == Action::None ||
            (action == Action::Skip && !waiting) || (action == Action::Teleport && !targetValid)) {
            return false;
        }
        requested = action;
        return true;
    }

    Action take() {
        const auto action = requested;
        requested = Action::None;
        return action;
    }
};

struct View {
    bool visible = false, paused = false, region = false;
    bool targetValid = false, fresh = false, resumable = false, running = false;
    bool replaySkipped = false;
    size_t completed = 0, total = 0;
    unsigned confirmed = 0;
    unsigned loaded = 0, nearbyCount = 0, snapshots = 0;
    float scanPosition[3]{};
    uint64_t revision = 0;
    float position[3]{};
    std::string status;

    float fraction() const {
        return total ? float(std::min(completed, total)) / float(total) : 0.f;
    }
};
} // namespace OculusRouteControl
