#pragma once
#include <cstdint>
#include <cstddef>
using EspVmCreate=uintptr_t(*)(uintptr_t,uint64_t,bool,uintptr_t);
using EspVmSwitch=void(*)(uintptr_t,unsigned,unsigned,bool,void*);
struct EspVmAvatar {EspVmCreate create;EspVmSwitch switchRole;uintptr_t object;uint64_t identity,context;unsigned operation;};
struct EspVmSilent {unsigned char*buffer;size_t size;const unsigned char*key;size_t keySize;unsigned char*const*coordinates;size_t count;const float*target;unsigned char*destination;};
using EspVmNotify=void(*)(uintptr_t,void*,void*);
struct EspVmTalent {EspVmNotify notify;uintptr_t manager;unsigned char*message;uint64_t guid;unsigned talent,runtime,depot;};
extern "C" uintptr_t esp_vm_avatar_execute(const EspVmAvatar*);
extern "C" int esp_vm_silent_patch(const EspVmSilent*);
extern "C" int esp_vm_talent_notify(const EspVmTalent*);

static_assert(sizeof(EspVmAvatar)==48 && offsetof(EspVmAvatar,operation)==40,"VM avatar layout");
static_assert(sizeof(EspVmSilent)==64 && offsetof(EspVmSilent,destination)==56,"VM silent layout");
static_assert(sizeof(EspVmTalent)==48 && offsetof(EspVmTalent,depot)==40,"VM talent layout");
