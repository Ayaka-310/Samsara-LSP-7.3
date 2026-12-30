#pragma once
#include <cstdint>
namespace ExtensionProfile {
struct Entry{uintptr_t rva;uint32_t words[4];};
inline constexpr Entry entries[]={
{0xabac65c,{0xa9bf4ffe,0xf0056068,0x3960ad09,0xb00562e8}},
{0x7e7e854,{0xd101c3ff,0xa9017bfd,0xa9026ffc,0xa90367fa}},
{0x9547ae8,{0xd10103ff,0xfd000bea,0x6d0223e9,0xa9034ffe}},
{0x9568078,{0xa9bf4ffe,0x90062088,0xf9448d09,0xf9400928}},
{0xd67ae28,{0xf81e0ffe,0xa9014ff4,0xd0040b08,0x2a0103f3}},
{0x109dfd88,{0x6f00e400,0xb900211f,0xad000100,0xb40001a0}},
{0x109e0284,{0xb40000a0,0xf9400808,0xb4000068,0xbd43cd00}},
{0x109e02a0,{0xb40002e0,0xf9400808,0xb40002a8,0x2f00e401}},
{0xf4b92ec,{0xd10503ff,0x6d0d2beb,0x6d0e23e9,0xa90f7ffd}},
{0xf4c7044,{0xd103c3ff,0x6d072beb,0x6d0823e9,0xa9097bfd}},
{0x9539234,{0xd10183ff,0x6d0133ed,0x6d022beb,0x6d0323e9}},
{0x9001238,{0xd10083ff,0xa9014ffe,0xb40001c0,0xf9400809}},
{0xbc1c388,{0xfc1e0fea,0x6d00a3e9,0xf9000ffe,0x1e204048}},
{0x97f5ff8,{0xfc1d0fea,0x6d0123e9,0xa9024ffe,0xb005fba8}},
{0x8ffe494,{0xd10283ff,0xf9003bfe,0xa90857f6,0xa9094ff4}},
};
inline constexpr uintptr_t player=0xabac65c;
inline constexpr uintptr_t entityById=0x7e7e854;
inline constexpr uintptr_t position=0x9547ae8;
inline constexpr uintptr_t elementComponent=0x9568078;
inline constexpr uintptr_t setElement=0xd67ae28;
inline constexpr uintptr_t getState=0x109dfd88;
inline constexpr uintptr_t getSpeed=0x109e0284;
inline constexpr uintptr_t setSpeed=0x109e02a0;
inline constexpr uintptr_t damagePart=0xf4b92ec;
inline constexpr uintptr_t applyElement=0xf4c7044;
inline constexpr uintptr_t moveEntity=0x9539234;
inline constexpr uintptr_t renderPosition=0x9001238;
inline constexpr uintptr_t teleport=0xbc1c388;
inline constexpr uintptr_t worldPosition=0x97f5ff8;
inline constexpr uintptr_t objectName=0x8ffe494;
inline constexpr uintptr_t animator=0x2b8;
inline constexpr uintptr_t runtimeId=0x3f4;
inline constexpr uintptr_t configId=0x448;
inline constexpr uintptr_t entityType=0x404;
inline constexpr uintptr_t gameObject=0x268;
inline constexpr uintptr_t transform=0x1f0;
inline constexpr uintptr_t componentOwner=0x28;
inline constexpr uintptr_t parts=0x1a0;
inline constexpr uintptr_t modifierConfig=0xa8;
inline constexpr uintptr_t destructible=0x11a;
inline constexpr uintptr_t entities=0x180;
inline constexpr uintptr_t globals=0x158095a0;
inline constexpr uintptr_t world=0x9070;
inline constexpr uintptr_t className=0x50;
inline constexpr unsigned energyBall=27;
}
