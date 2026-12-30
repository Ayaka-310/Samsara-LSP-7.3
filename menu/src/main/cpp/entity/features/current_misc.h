#pragma once
#include <cstdint>
extern "C" {void esp_misc_tick(uintptr_t,int);void esp_misc_windows();void esp_misc_stop();}
inline constexpr float battleCollectRadius=3.f;
bool esp_battle_collect_enabled(bool chest);
void esp_battle_collect_set(bool chest,bool enabled);
unsigned esp_battle_collect_count(bool chest);
bool esp_battle_pickup_failed();
// Game-thread lease for the coordinate pickup route; false only releases it.
int esp_silent_pickup_range(bool wanted);
void esp_anchor_overlay();
void esp_phone_teleport_to(float x,float y,float z);
