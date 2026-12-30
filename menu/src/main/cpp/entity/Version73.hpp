#pragma once
#include "EntitySnapshot.hpp"
#include "FeatureRuntime.hpp"
#include <deque>
namespace Version73 {
bool supported(uintptr_t module);
bool prepare(uintptr_t module);
uintptr_t tickAddress(uintptr_t module);
EntityDrawing::Snapshot sample(uintptr_t module,bool drawing,bool team,float distance);
bool switchCharacter(int slot,uint64_t guid,uint32_t config);
void glowConfigure(const EntityDrawing::GlowOptions& options);
std::string takeGlowNotice();
void glowTick(uintptr_t module);
void capeConfigure(bool enabled,int style,float length,float width,bool motion);
void capeTick(uintptr_t module);
void features(uintptr_t module,const std::array<GameFeatures::Config,GameFeatures::Count>& config,
              std::array<GameFeatures::State,GameFeatures::Count>& states,
              const std::deque<std::pair<int,int>>& commands={},const std::string& builtin={});
}
