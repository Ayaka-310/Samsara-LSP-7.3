#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <random>
#include <sstream>
#include <cstdio>
#include <cstring>
#include <cstdlib>

namespace AuraOptions {
enum Field {
    RandomDamage, MinimumDamage, MaximumDamage, RandomElement, ElementMask, TargetLimit,
    Loop, Radius, FixedDamage, Frequency, PrimaryElement, SecondaryElement, FieldCount
};
inline constexpr int elements[] = {0, 1, 2, 3, 4, 5, 7, 8};
inline constexpr const char* elementNames[] = {"物理", "火", "水", "草", "雷", "冰", "风", "岩"};
inline constexpr float defaults[] = {0, 1, 100, 0, 255, 0, 1, 10, 100, 1, 0, 0};
inline constexpr float minimum[] = {0, 1, 1, 0, 0, 0, 0, .5f, 1, .001f, 0, 0};
inline constexpr float maximum[] = {1, 20000000, 20000000, 1, 255, 65536, 1, 1000, 2147483647.f, 1000, 8, 8};
inline bool capacity(size_t submitted,int limit){return limit==0||submitted<size_t(limit);}
inline bool parseFrequency(const std::string& text,float& value){
 if(text.empty()||text.size()>32)return false;
 char* end=nullptr;float parsed=std::strtof(text.c_str(),&end);
 if(end!=text.c_str()+text.size()||!std::isfinite(parsed)||parsed<.001f||parsed>1000)return false;
 value=parsed;return true;
}
inline std::atomic<float> values[2][FieldCount]{};
struct Defaults {
    Defaults() { for (auto& row : values) for (int i = 0; i < FieldCount; ++i) row[i] = defaults[i]; }
};
inline Defaults initialize;

inline bool validElement(int value) {
    return std::find(std::begin(elements), std::end(elements), value) != std::end(elements);
}
inline float option(int aura, int field) {
    return aura >= 0 && aura < 2 && field >= 0 && field < FieldCount ? values[aura][field].load() : 0;
}
inline void configure(int aura, int field, float value) {
    if (aura < 0 || aura >= 2 || field < 0 || field >= FieldCount || !std::isfinite(value)) return;
    value = std::clamp(value, minimum[field], maximum[field]);
    if (field != Radius && field != Frequency) value = std::round(value);
    if ((field == PrimaryElement || field == SecondaryElement) && !validElement(int(value))) value = 0;
    values[aura][field] = value;
}
inline int savedFields(int aura) { return aura ? FieldCount : 6; }
inline std::string settingsText() {
    std::ostringstream out;
    out.precision(9);
    for (int aura = 0; aura < 2; ++aura) for (int field = 0; field < savedFields(aura); ++field)
        out << "dual_aura_" << aura << '_' << field << ' ' << option(aura, field) << '\n';
    return out.str();
}
inline bool loadSetting(const char* key, float value) {
    if (!key || !std::isfinite(value)) return false;
    for (int aura = 0; aura < 2; ++aura) for (int field = 0; field < savedFields(aura); ++field) {
        char expected[32];std::snprintf(expected, sizeof expected, "dual_aura_%d_%d", aura, field);
        if (!std::strcmp(key, expected)) { configure(aura, field, value);return true; }
    }
    return false;
}
struct Config {
    bool randomDamage, randomElement, loop;
    unsigned mask;
    int limit, primary, secondary;
    float minimumDamage, maximumDamage, fixedDamage, radius, frequency;
};
inline Config config(int aura) {
    Config out{};
    out.randomDamage = option(aura, RandomDamage) != 0;
    out.randomElement = option(aura, RandomElement) != 0;
    out.loop = option(aura, Loop) != 0;
    out.mask = unsigned(option(aura, ElementMask)) & 255u;
    out.limit = int(option(aura, TargetLimit));
    out.primary = int(option(aura, PrimaryElement));
    out.secondary = int(option(aura, SecondaryElement));
    out.minimumDamage = std::min(option(aura, MinimumDamage), option(aura, MaximumDamage));
    out.maximumDamage = std::max(option(aura, MinimumDamage), option(aura, MaximumDamage));
    out.fixedDamage = option(aura, FixedDamage);
    out.radius = option(aura, Radius);
    out.frequency = option(aura, Frequency);
    return out;
}
struct Sample { bool usable = false; float damage = 0; int primary = 0, secondary = 0, parts = 1; };
template<class Generator> Sample sample(const Config& config, Generator& generator) {
    Sample out;
    if (config.randomElement && !config.mask) return out;
    out.primary = config.primary;
    if (config.randomElement) {
        int selected[8]{}, count = 0;
        for (int i = 0; i < 8; ++i) if (config.mask & (1u << i)) selected[count++] = elements[i];
        out.primary = selected[std::uniform_int_distribution<int>(0, count - 1)(generator)];
    }
    out.damage = config.randomDamage ? float(std::uniform_int_distribution<int>(
        int(config.minimumDamage), int(config.maximumDamage))(generator)) : config.fixedDamage;
    out.secondary = config.secondary;
    // When random selection is active, every dispatched element must be in the selected pool.
    if (config.randomElement && out.secondary) {
        bool selected = false;
        for (int i = 0; i < 8; ++i) if (elements[i] == out.secondary && (config.mask & (1u << i))) selected = true;
        if (!selected) out.secondary = 0;
    }
    out.parts = out.secondary && out.secondary != out.primary && out.damage >= 2 ? 2 : 1;
    out.usable = validElement(out.primary) && std::isfinite(out.damage) && out.damage >= 1 && out.damage <= 2147483647.f;
    return out;
}
}
