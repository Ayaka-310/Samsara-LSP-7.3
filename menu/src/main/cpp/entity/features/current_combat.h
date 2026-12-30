#pragma once
#include <cstdint>
inline constexpr float combatFlightMaxSpeed=100.f;
inline constexpr float combatFlightDefaultSpeed=combatFlightMaxSpeed/2.f;
extern "C" {
void esp_combat_tick(uintptr_t,int);
void esp_combat_stop();
const char* esp_combat_story_status();
int esp_combat_story_camera_blocked();
void esp_combat_story_camera_block(int);
void esp_combat_story_camera_restore();
const char* esp_combat_story_camera_status();
const char* esp_combat_flight_status();
int esp_combat_get(int);void esp_combat_set(int,int);
int esp_combat_status(int);uint64_t esp_combat_count(int);
float esp_combat_option(int);void esp_combat_set_option(int,float);
}
