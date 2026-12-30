#pragma once
#include "combat_extensions_profile.h"
namespace MojingProfile {
using namespace ExtensionProfile;
struct PortEntry{uintptr_t rva;uint32_t words[4];};
inline constexpr PortEntry entries[]={
{0x90021b4,{0xb40001c0,0xf9400808,0xb4000188,0xf9402509}},
{0x900222c,{0xb40000a0,0xf9400808,0xb4000068,0xaa0803e0}},
{0x9001be8,{0xd10083ff,0xf9000bfe,0xb4000200,0xf9400808}},
{0x9001c74,{0xd10083ff,0xa9014ffe,0x529f46a8,0xaa0003f3}},
{0x90012b4,{0xb40000a0,0xf9400808,0xb4000068,0xaa0803e0}},
{0x80e5ca4,{0xf81e0ffe,0xa9014ff4,0x2a0203f4,0xaa0103f3}},
{0x109dd1c8,{0x17c49989,0x17c48340,0x17c48d50,0x17c484eb}},
{0x109e0988,{0xf81f0ffe,0xb4000140,0xf9400808,0xb4000108}},
{0x957a224,{0xb00640c8,0xf9414908,0xbd410500,0xd65f03c0}},
{0x957a234,{0x16d4abfa,0xb00640c8,0xf9414908,0xb940d500}},
{0xc80593c,{0xb40000a0,0xf9400808,0xb4000068,0xbd4a7d00}},
{0xc805958,{0xb40000a0,0xf9400808,0xb4000068,0xbd0a7d00}},
{0x9dd0dd0,{0xb005d1c8,0xf942d108,0x91404109,0xf97cb520}},
{0x9dd3154,{0x6dbc23e9,0xa9015ffe,0xa90257f6,0xa9034ff4}},
{0x112f601c,{0xd10083ff,0xf9000bfe,0xb4000160,0xf9400809}},
{0x112f6098,{0xd10083ff,0xf9000bfe,0xaa0003e8,0xb4000240}},
{0xacb4a30,{0xb0055aa8,0x52928809,0xf942d108,0xf8696900}},
{0x8ebc504,{0xf81e0ffe,0xa9014ff4,0xb4000420,0xaa0003e8}},
{0x112eda44,{0xd100c3ff,0xf90013fe,0x2d0287e0,0x1e2040c0}},
{0x8e7b9e4,{0xa9be57fe,0xa9014ff4,0x90fbb621,0x91050821}},
{0x8ed74ac,{0xf81e0ffe,0xa9014ff4,0x90066173,0x39505a68}},
{0xbc0f868,{0xfc1c0fe8,0xa9015ffe,0xa90257f6,0xa9034ff4}},
{0xd06f430,{0xa9bf4ffe,0xb0043868,0xaa0003f3,0x396f1508}},
{0xd06f574,{0xa9bf4ffe,0xb0043868,0x2a0103e2,0xaa0003f3}},
{0xb03e228,{0xf81f0ffe,0xd0053c09,0xaa0103e8,0xaa0003e1}},
{0xc806d20,{0x1609f8bd,0x1609f8fe,0x1609f96e,0x9004ac88}},
{0xc805b24,{0xb40000e0,0xf9400808,0xb40000a8,0x91219108}},
{0xc8068fc,{0x1609f976,0xd100c3ff,0xf90013fe,0x910053e1}},
{0x8383dfc,{0xd101c3ff,0xa9017bfd,0xa9026ffc,0xa90367fa}},
};
inline constexpr uintptr_t getScale=0x90021b4;
inline constexpr uintptr_t setScale=0x900222c;
inline constexpr uintptr_t getEuler=0x9001be8;
inline constexpr uintptr_t setEuler=0x9001c74;
inline constexpr uintptr_t setRenderPosition=0x90012b4;
inline constexpr uintptr_t children=0x80e5ca4;
inline constexpr uintptr_t human=0x109dd1c8;
inline constexpr uintptr_t bone=0x109e0988;
inline constexpr uintptr_t getTime=0x957a224;
inline constexpr uintptr_t setTime=0x957a234;
inline constexpr uintptr_t getDither=0xc80593c;
inline constexpr uintptr_t setDither=0xc805958;
inline constexpr uintptr_t sky=0x9dd0dd0;
inline constexpr uintptr_t weather=0x9dd3154;
inline constexpr uintptr_t velocity=0x112f601c;
inline constexpr uintptr_t setVelocity=0x112f6098;
inline constexpr uintptr_t eventManager=0xacb4a30;
inline constexpr uintptr_t create=0x8ebc504;
inline constexpr uintptr_t raycast=0x112eda44;
inline constexpr uintptr_t type=0x8e7b9e4;
inline constexpr uintptr_t string=0x8ed74ac;
inline constexpr uintptr_t moveRatio=0xbc0f868;
inline constexpr uintptr_t eventPosition=0xd06f430;
inline constexpr uintptr_t eventTarget=0xd06f574;
inline constexpr uintptr_t eventDispatch=0xb03e228;
inline constexpr uintptr_t camera=0xc806d20;
inline constexpr uintptr_t viewRect=0xc805b24;
inline constexpr uintptr_t project=0xc8068fc;
inline constexpr uintptr_t motionDecode=0x8383dfc;
inline constexpr uintptr_t motionInfo=0x6d8;
inline constexpr uintptr_t motionState=0x4c;
inline constexpr uintptr_t motionRotation=0x40;
inline constexpr uintptr_t raycastPoint=0x8;
inline constexpr uintptr_t moveRatioField=0x734;
inline constexpr uintptr_t body=0x258;
inline constexpr uintptr_t eventDamage=0x3c;
inline constexpr uintptr_t eventAux=0x40;
inline constexpr int bodyBones[]={10,8,13,14,1,2};
inline constexpr uint32_t motionFly=13;
}
