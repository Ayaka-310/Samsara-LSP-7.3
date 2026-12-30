#pragma once
#include <cstdint>
#include <cmath>
namespace SilentWait {
inline float normalized(float seconds){return !std::isfinite(seconds)?3.f:seconds<1.f?1.f:seconds>60.f?60.f:seconds;}
inline uint64_t milliseconds(float seconds){return static_cast<uint64_t>(normalized(seconds)*1000.f+.5f);}
}
