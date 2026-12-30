#pragma once
#include <cstdint>
#include <set>
#include <string>
#include <vector>
#include "teleport_coordinates.h"
struct CurrentTeleportSnapshot{
 float position[3]{},saved[3]{};
 bool available=false,haveSaved=false;int records=0,index=-1;
 uint64_t revision=0,readRevision=0;char message[256]{};
};
struct TeleportRangeSettings{
 std::set<std::string> names;
 float radius=100.f,stop=1.5f;
 bool enabled=false;
 uint64_t revision=0;
};
struct TeleportRangeTarget{float x=0,y=0,z=0,distance=0;uint32_t runtime=0;};
TeleportRangeSettings esp_tp_range_settings();
void esp_tp_set_range_settings(const TeleportRangeSettings&);
bool esp_tp_range_active();
std::string esp_tp_range_status();
void esp_tp_range_sample(uintptr_t base,uintptr_t world,uint32_t actor,uint64_t revision,const TeleportRangeTarget&);
std::vector<std::string> esp_tp_coordinate_files();
std::string esp_tp_coordinate_filename();
std::vector<TeleportCoordinates::Position> esp_tp_coordinate_records();
bool esp_tp_select_coordinate_file(const std::string&);
extern "C" {
void esp_tp_tick(uintptr_t);void esp_tp_stop();
void esp_tp_snapshot(CurrentTeleportSnapshot*,int);
void esp_tp_request(int,float,float,float,int);
void esp_tp_request_aim(uintptr_t entity,uint32_t runtime,uint32_t config,unsigned kind);
int esp_tp_aim();void esp_tp_set_aim(int);
float esp_tp_range();void esp_tp_set_range(float);
const char*esp_tp_coordinate_file();
}
