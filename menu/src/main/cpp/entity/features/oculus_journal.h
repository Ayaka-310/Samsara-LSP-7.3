#pragma once
#include "silent_route_progress.h"
#include <array>
#include <cctype>
#include <map>
#include <vector>
#include <string>
#include <tuple>
#include <set>

namespace OculusJournal {
inline std::string category(unsigned category, uint32_t scene = 3) {
    return "c_" + std::to_string(category) + (scene == 3 ? "" : "_s" + std::to_string(scene));
}

inline std::string embeddedKey(const std::string& key, uint32_t scene) {
    return scene == 3 ? key : "s_" + std::to_string(scene) + "_" + key;
}

inline std::string coordinate(uint32_t scene, const float* xyz) {
    SilentRouteProgress::Digest hash;
    hash.add(scene);
    for (unsigned axis = 0; axis < 3; ++axis)
        hash.add(xyz[axis]);
    return "p_" + std::to_string(hash.value);
}

inline std::string imported(const std::string& filename,
                            const std::vector<std::array<float, 3>>& positions,
                            uint32_t scene = 3) {
    SilentRouteProgress::Digest hash;
    hash.text(filename);
    for (const auto& xyz : positions)
        hash.text(coordinate(scene, xyz.data()));
    return "i_" + std::to_string(hash.value);
}
enum class Status : char { Scanned = 'E', Skipped = 'S', Confirmed = 'C' };

struct Stats {
    size_t processed = 0, skipped = 0, confirmed = 0;
};

struct Entry {
    std::string group, key;
    Status status = Status::Scanned;
};

class Store {
    using Identity = std::pair<std::string, std::string>;
    std::string path_;
    std::map<Identity, Status> entries_;
    std::map<std::string, Stats> stats_;
    uint64_t revision_ = 0;

    static bool valid(const std::string& text) {
        if (text.empty() || text.size() > 128)
            return false;
        for (unsigned char c : text)
            if (!std::isalnum(c) && c != '_' && c != '-')
                return false;
        return true;
    }

    static uint64_t digest(const std::map<Identity, Status>& entries) {
        SilentRouteProgress::Digest hash;
        hash.text("oculus-journal-v1");
        for (const auto& entry : entries) {
            hash.text(entry.first.first);
            hash.text(entry.first.second);
            hash.add(entry.second);
        }
        return hash.value;
    }

    void rebuild() {
        ++revision_;
        stats_.clear();
        for (const auto& entry : entries_) {
            auto& stats = stats_[entry.first.first];
            ++stats.processed;
            stats.skipped += entry.second == Status::Skipped;
            stats.confirmed += entry.second == Status::Confirmed;
        }
    }

    bool write(const std::map<Identity, Status>& next) {
        if (path_.empty() || next.size() > 100000)
            return false;
        const auto temp = path_ + ".tmp";
        FILE* file = fopen(temp.c_str(), "w");
        if (!file)
            return false;
        bool good = fprintf(file,
                            "oculus-journal-v1 %zu %llu\n",
                            next.size(),
                            (unsigned long long)digest(next)) > 0;
        for (const auto& entry : next)
            good = fprintf(file,
                           "%s %s %c\n",
                           entry.first.first.c_str(),
                           entry.first.second.c_str(),
                           char(entry.second)) > 0 &&
                   good;
        good = fflush(file) == 0 && good;
#if defined(_WIN32)
        good = _commit(_fileno(file)) == 0 && good;
#else
        good = fsync(fileno(file)) == 0 && good;
#endif
        good = fclose(file) == 0 && good;
#if defined(_WIN32)
        const bool replaced =
            good && MoveFileExA(temp.c_str(),
                                path_.c_str(),
                                MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
#else
        const bool replaced = good && rename(temp.c_str(), path_.c_str()) == 0;
#endif
        if (!replaced) {
            remove(temp.c_str());
            return false;
        }
        entries_ = next;
        rebuild();
        return true;
    }

  public:
    uint64_t revision() const {
        return revision_;
    }

    bool open(const std::string& path) {
        FILE* file = fopen(path.c_str(), "r");
        if (!file) {
            if (errno != ENOENT)
                return false;
            path_ = path;
            entries_.clear();
            rebuild();
            return true;
        }
        char line[400]{}, extra = 0;
        unsigned long long count = 0, checksum = 0;
        bool good =
            fgets(line, sizeof line, file) &&
            sscanf(line, "oculus-journal-v1 %llu %llu %c", &count, &checksum, &extra) == 2 &&
            count <= 100000;
        std::map<Identity, Status> next;
        for (size_t i = 0; good && i < count; ++i) {
            char group[129]{}, key[129]{}, status = 0;
            good = fgets(line, sizeof line, file) &&
                   sscanf(line, "%128s %128s %c %c", group, key, &status, &extra) == 3 &&
                   valid(group) && valid(key) && (status == 'E' || status == 'S' || status == 'C');
            if (good)
                good = next.emplace(Identity{group, key}, Status(status)).second;
        }
        good =
            good && fscanf(file, " %c", &extra) == EOF && !ferror(file) && digest(next) == checksum;
        fclose(file);
        if (!good)
            return false;
        path_ = path;
        entries_ = std::move(next);
        rebuild();
        return true;
    }

    bool contains(const std::string& group, const std::string& key) const {
        return entries_.count({group, key}) != 0;
    }

    bool has(const std::string& group, const std::string& key, Status status) const {
        const auto it = entries_.find({group, key});
        return it != entries_.end() && it->second == status;
    }

    Stats stats(const std::string& group) const {
        const auto it = stats_.find(group);
        return it == stats_.end() ? Stats{} : it->second;
    }

    Stats stats(const std::string& group, const std::set<std::string>& keys) const {
        Stats result;
        for (const auto& key : keys) {
            const auto it = entries_.find({group, key});
            if (it == entries_.end())
                continue;
            ++result.processed;
            result.skipped += it->second == Status::Skipped;
            result.confirmed += it->second == Status::Confirmed;
        }
        return result;
    }

    bool mark(const std::string& group, const std::string& key, Status status) {
        if (!valid(group) || !valid(key) ||
            (status != Status::Scanned && status != Status::Skipped && status != Status::Confirmed))
            return false;
        auto next = entries_;
        const auto it = next.find({group, key});
        if (it != next.end() && (it->second == status || it->second == Status::Confirmed ||
                                 (it->second == Status::Skipped && status == Status::Scanned)))
            return true;
        next[{group, key}] = status;
        return write(next);
    }

    bool clear(const std::string& group) {
        auto next = entries_;
        for (auto it = next.begin(); it != next.end();)
            if (it->first.first == group)
                it = next.erase(it);
            else
                ++it;
        return write(next);
    }

    // Coordinate progress and manual-skip history can be reset independently.
    bool clearProgress(const std::string& group, bool skipped) {
        auto next = entries_;
        for (auto it = next.begin(); it != next.end();) {
            const auto& name = it->first.first;
            const bool match = name == group && ((it->second == Status::Skipped) == skipped);
            const bool auxiliary = skipped &&
                (name == "m_" + group || name == "r_" + group || name == "m_r_" + group);
            if (match || auxiliary)
                it = next.erase(it);
            else
                ++it;
        }
        return write(next);
    }
};
} // namespace OculusJournal
