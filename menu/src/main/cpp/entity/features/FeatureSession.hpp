#pragma once
#include <atomic>
#include <cstdint>
namespace FeatureSession {
inline std::atomic<uintptr_t> module{0};
inline bool allowed(){return module.load()!=0;}
}
