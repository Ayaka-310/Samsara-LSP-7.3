#pragma once
#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>
#include "current_spawn.h"
namespace MojingPorts {
enum Feature { Stamina,Glider,MoveSpeed,WeaponScale,Seelie,Gather,MonsterFall,Freeze,Rotate,Scale,Bones,NoBlur,DialogSpeed,ClockSkip,Weather,OriginalAura,DestroyFloor,RotationSync,FeatureCount };
enum Option { MoveFactor,GliderFactor,GliderVertical,WeaponFactor,WorldRange,WorldInterval,GatherMask,OffsetX,OffsetY,OffsetZ,RotateMask,RotateAxes,RotateSpeed,ScaleMask,ScaleX,ScaleY,ScaleZ,BoneMask,BoneFactor,DialogFactor,WeatherIndex,AuraDamage,AuraInterval,AuraLimit,AuraElement,AuraRandom,AuraMax,OptionCount };
struct Point {float x=0,y=0,z=0;};
struct Label {uint32_t id=0,config=0,kind=0;Point screen,world;float distance=0;std::string name;};
struct Drawing {
 bool enabled=false,lines=false,names=true,distances=true,ids=false,debug=false,icons=false,count=false,arrows=false,all=false,rainbow=false,routeMarkers=false;
 int origin=2;float range=200,iconScale=1,countX=.02f,countY=.08f;
 uint32_t colors[3]={0xffd2f26a,0xff8888ff,0xffa8e6ff};
};
void tick(uintptr_t,bool);
void stop();
bool enabled(int);
void set(int,bool);
float option(int);
void configure(int,float);
const char*status(int);
uint64_t calls(int);
bool needsMotion();
bool needsAttack();
void motion(void*);
bool flightInput(int,bool);
void attackElement(uint32_t,void*);
bool packetWanted();
bool patchRotation(uint8_t*,size_t);
void adjustSpawn(SpawnRuntime::Request&);
bool startSpawn(bool random,const std::vector<uint32_t>& ids,float rate,bool network,int target);
void stopSpawn();
Drawing drawing();
void configureDrawing(const Drawing&);
std::vector<Label> labels();
unsigned listed();
bool popAim(bool gather);
bool aimPending();
void requestAim(uintptr_t,uint32_t);
void moveUp();
void requestMap(float,float);
void requestClock();
void routeLoad(const std::string&);
bool routeRemove(const std::string&);
void routeStep(int,bool);
void volumeKey(int);
std::vector<Point> routePoints();
int routeIndex();
std::string routeMessage();
bool volumeEnabled();
void setVolumeEnabled(bool);
int overlayFps();
void setOverlayFps(int);
}
