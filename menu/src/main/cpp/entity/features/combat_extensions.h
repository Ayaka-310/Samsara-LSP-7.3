#pragma once
#include <cstdint>
namespace CombatExtensions {
enum Feature { MultiAttack, AttackElement, AttackSpeed, CharacterSpeed, AutoDestroy, Particle, ElementApply, FeatureCount };
enum Option { Repeats, Element, RandomElement, AttackFactor, CharacterFactor, DestroyRange, DestroyInterval, DestroyMask, ParticleMode, ParticleRange, ApplyElement, ApplyQuantity, ApplyLevel, ApplyRange, ApplyInterval, ApplySelf, ApplyCombo, ApplyRemote, ApplyRotate, ApplyEnemies, OptionCount };
using Attack=void(*)(void*,uint32_t,void*,bool,void*,void*);
void tick(uintptr_t,bool);
bool prepare(uintptr_t);
bool destroySelected(uintptr_t);
void stop();
bool needsAttack();
void attack(void*,uint32_t,void*,bool,void*,void*,Attack);
bool enabled(int);
void set(int,bool);
float option(int);
void configure(int,float);
const char* status(int);
uint64_t calls(int);
}
