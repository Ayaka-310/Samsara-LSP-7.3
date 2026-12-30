#include "feature_vm_core.h"
#include <cstring>
#ifdef ESP_FEATURE_VM
#define FEATURE_VM __attribute__((annotate("obf: vm(hardened=1)"),noinline))
#else
#define FEATURE_VM
#endif
#if defined(ESP_FEATURE_VM) || defined(ESP_SILENT_VM)
#define SILENT_VM __attribute__((annotate("obf: vm(hardened=1)"),noinline))
#else
#define SILENT_VM
#endif
// Keep native boolean calling conventions at a small ABI boundary.
extern "C" __attribute__((noinline)) uintptr_t esp_vm_native_create(const EspVmAvatar*p){return p->create(p->object,p->identity,false,p->context);}
extern "C" __attribute__((noinline)) void esp_vm_native_switch(const EspVmAvatar*p){p->switchRole(p->object,unsigned(p->identity),0,false,nullptr);}
extern "C" FEATURE_VM uintptr_t esp_vm_avatar_execute(const EspVmAvatar*p){
 if(uintptr_t(p)==0||!p->object)return 0;
 if(p->operation==0){if(uintptr_t(p->create)==0)return 0;return esp_vm_native_create(p)&0x00ffffffffffffffULL;}
 if(p->operation!=1||uintptr_t(p->switchRole)==0||!p->identity||p->identity>0xffffffffULL)return 0;
 if(p->context!=p->identity)esp_vm_native_switch(p);
 return 1;
}
extern "C" SILENT_VM int esp_vm_silent_patch(const EspVmSilent*p){
 if(uintptr_t(p)==0||uintptr_t(p->buffer)==0||uintptr_t(p->key)==0||!p->keySize||uintptr_t(p->coordinates)==0||uintptr_t(p->target)==0||uintptr_t(p->destination)==0||!p->size||p->size>65536||p->keySize>8192||!p->count||p->count>p->size||p->count%3)return 0;
 for(size_t i=0;i<p->count;i++)if(uintptr_t(p->coordinates[i])==0)return 0;
 for(size_t i=0;i<p->count;i++){auto src=reinterpret_cast<const unsigned char*>(p->target+i%3);for(unsigned j=0;j<4;j++)p->coordinates[i][j]=src[j];}
 for(size_t i=0;i<p->size;i++)p->buffer[i]^=p->key[i%p->keySize];
 for(size_t i=0;i<p->size;i++)p->destination[i]=p->buffer[i];return 1;
}
extern "C" __attribute__((noinline)) void esp_vm_native_notify(const EspVmTalent*p){p->notify(p->manager,p->message,nullptr);}
extern "C" FEATURE_VM int esp_vm_talent_notify(const EspVmTalent*p){
 if(uintptr_t(p)==0||uintptr_t(p->notify)==0||!p->manager||uintptr_t(p->message)==0)return 0;
 *(uint64_t*)(p->message+0x18)=p->guid;*(unsigned*)(p->message+0x20)=p->talent;*(unsigned*)(p->message+0x24)=p->runtime;*(unsigned*)(p->message+0x28)=p->depot;
 esp_vm_native_notify(p);return 1;
}
