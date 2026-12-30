#include "current_spawn.h"
#include "mojing_ports.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <vector>
#include <fstream>
#include "SpawnLayout.hpp"
#include "PositionEditor.hpp"

#if !defined(MODGLASS_REGION_GLOBAL) || !MODGLASS_REGION_GLOBAL
#include "current_components.h"
#include <elf.h>
#include <fcntl.h>
#include <sys/uio.h>
#include <unistd.h>
#endif

namespace SpawnRuntime {
namespace {
using Clock = std::chrono::steady_clock;
struct Shared {
 std::mutex mutex;
 Snapshot value;
 Detail::Queue queue;
 Detail::Loop loop;
 uint64_t generation = 1, stopSerial = 0, batchCancelSerial = 0;
 SpawnLayout::Layout layout;
 Kind layoutKind=Kind::Gadget;
 size_t layoutIndex=0;
 uint64_t layoutGeneration=0;
 bool layoutActive=false,layoutOrigin=false;
 bool layoutSync=false;
 SpawnLayout::Point origin;
 PositionEditor::Placement layoutPlacement;
};
Shared& shared() { static Shared s; return s; }
[[maybe_unused]] double seconds(Clock::time_point point) {
 return std::chrono::duration<double>(point.time_since_epoch()).count();
}
[[maybe_unused]] void cancelLoop(Shared& s,const std::string& reason) {
 s.layoutActive=false;
 ++s.batchCancelSerial;
 s.value.batchActive=false;
 if(s.loop.active()) {
  s.loop.stop();s.value.loopActive=false;s.value.loopMessage=reason;
 }
}

#if defined(MODGLASS_REGION_GLOBAL) && MODGLASS_REGION_GLOBAL
void unsupported() {
 auto& s = shared();
 s.value = {};
 s.value.message = "实体生成仅支持已核对的国服版本";
 s.queue.cancel();
 s.loop.stop();
}
#else
// These addresses belong only to CN Build ID 6d85e3141bcd6b508f3e853bab508cc407278eac.
// No global profile may translate or execute this branch.
constexpr uintptr_t globalsRva = 0x158095a0;
struct Vec3 { float x, y, z; };
static_assert(sizeof(Vec3) == 12, "AAPCS64 Vector3 HFA");
struct Entry { uintptr_t rva; uint32_t first, second; };
constexpr Entry entries[] = {
 {0x9eea8fc,0xd10743ff,0xfd00b3ee}, {0x9ee44ec,0xd10303ff,0x6d062beb},
 {0x9eecc7c,0xf81f0ffe,0xd005c7e8}, {0x9ee9a60,0xf81f0ffe,0xb005c808},
 {0x9ee46b0,0xf81f0ffe,0xd005c828}, {0x8ed74ac,0xf81e0ffe,0xa9014ff4},
 {0x7e7e854,0xd101c3ff,0xa9017bfd}, {0xabac65c,0xa9bf4ffe,0xf0056068},
 {0x9547ae8,0xd10103ff,0xfd000bea}, {0xa386d58,0xd10103ff,0xa900fbff},
 {0x7e8be90,0xd10183ff,0xa90307fe}, {0xb7acdfc,0xd10643ff,0x6d0f3bef},
 {0xb7a5ae8,0x6db63bef,0x6d0133ed}, {0xb708fa0,0x90050788,0x395ecd08}
};
// Only the examined ordinary branches are supported, not runtime IFix replacements.
constexpr uintptr_t ordinaryFlags[] = {
 0x157ea587,0x157ea5f1,0x157ea61d,0x157ea5cf,0x157ea59b,
 0x1576ccde,0x1576ccf8,0x157f87b3,0x157706a2,0x1577074f,0x157706dc,
 0x157bb82b,0x157e82e4,0x1576aabd,0x157e837d,0x1576b5cc,
 0x1579cc2c,0x157e847f,0x157cbab6,0x157f2663,0x1576ccd3,
 0x1576ccf3,0x157919af,0x157918d4,0x157f2674,0x15770710,
 0x15770665,0x15770701,0x157707a8
};
// This optional path is checked separately: an unavailable notification path
// must not disable the existing local creation and cleanup functions.
constexpr Entry syncEntries[] = {
 {0x919b740,0xd10143ff,0xa900fbff}, {0x919c790,0xf81e0ffe,0xa9014ff4},
 {0xec74384,0xf81d0ffe,0xa90157f6}, {0xbb5408c,0xfc1d0fea,0x6d0123e9},
 {0xf881180,0xd101c3ff,0xfd0023ea}, {0xce44610,0xd101c3ff,0xa9017bfd},
 {0x9540934,0x3950c000,0xd65f03c0}, {0x9886c54,0xd100c3ff,0xa90157fe},
 {0x91fe660,0xd10383ff,0xa9087bfd}, {0x954a758,0xd10083ff,0xa9014ffe},
 {0x988aef4,0xa9be57fe,0xa9014ff4}, {0x95532bc,0xf81d0ffe,0xa90157f6},
 {0x7e820e0,0xd10243ff,0x6d013bef}, {0x9885284,0xa9be57fe,0xa9014ff4},
 {0x95427ac,0xf81d0ffe,0xa90157f6}, {0x9887b80,0xd100c3ff,0xa90157fe},
 {0x7e8f8f4,0xd10443ff,0x6d073bef}
};
constexpr uintptr_t syncOrdinaryFlags[] = {
 0x15798d88,0x15798d46,0x15798d94,0x157c7e2f,0x157e9472,0x157c7de3,
 0x1579198e,0x15775acd,0x15775ade,0x15776ba8,0x157f2653,0x157e831a,
 0x15790057,0x157c21e4,0x157e82d1,0x157cb2e5,
 0x157f2680,0x157e83a5,0x15770684,0x157f2640,0x157e829f,0x157f265c,0x157706fe
};
constexpr Entry teammateEntries[] = {
 {0x95cadf4,0xf00611a8,0xaa0003e1}, {0x95c4a34,0xa9be57fe,0xa9014ff4},
 {0x9575b74,0x90061468,0xaa0003e1}, {0x95c8110,0xd10183ff,0xf9001bfe}
};
constexpr uintptr_t teammateFlags[]={0x15801ea1,0x15801e63,0x15801d82,0x15801e4b};
class Memory {
 const pid_t pid=getpid();
 int fd=-1;
public:
 Memory() {
  char path[64]{}; std::snprintf(path,sizeof path,"/proc/%ld/mem",long(pid));
  fd=open(path,O_RDONLY|O_CLOEXEC);
 }
 ~Memory() { if(fd>=0) close(fd); }
 bool read(uintptr_t address,void* out,size_t length) {
  address &= 0x00ffffffffffffffULL;
  if(address<65536 || address>=(1ULL<<48) || length>65536 || address+length<address) return false;
  iovec local{out,length}, remote{reinterpret_cast<void*>(address),length};
  if(process_vm_readv(pid,&local,1,&remote,1,0)==ssize_t(length)) return true;
  return fd>=0 && pread(fd,out,length,address)==ssize_t(length);
 }
 template<class T> T value(uintptr_t address) {
  T result{}; return read(address,&result,sizeof result) ? result : T{};
 }
 bool write(uintptr_t address,const void* bytes,size_t length) {
  address &= 0x00ffffffffffffffULL;
  if(address<65536 || address>=(1ULL<<48) || !length || length>16 ||
     address+length<address) return false;
  iovec local{const_cast<void*>(bytes),length}, remote{reinterpret_cast<void*>(address),length};
  return process_vm_writev(pid,&local,1,&remote,1,0)==ssize_t(length);
 }
 bool available() {
  const uint32_t sample=0x4d474c53; uint32_t copy=0;
  return read(reinterpret_cast<uintptr_t>(&sample),&copy,sizeof copy) && copy==sample;
 }
};
uintptr_t pointer(Memory& m, uintptr_t address) {
 return m.value<uintptr_t>(address) & 0x00ffffffffffffffULL;
}
bool object(Memory& m, uintptr_t p) {
 const auto klass = pointer(m,p), name = pointer(m,klass+0x50);
 char first = 0;
 return klass && name && m.read(name,&first,1) && first;
}
bool build(Memory& m, uintptr_t base) {
 Elf64_Ehdr h{};
 if(!base || !m.read(base,&h,sizeof h) || std::memcmp(h.e_ident,ELFMAG,4) ||
    h.e_ident[EI_CLASS] != ELFCLASS64 || h.e_machine != EM_AARCH64 ||
    h.e_phentsize != sizeof(Elf64_Phdr) || h.e_phnum > 128 || h.e_phoff > 65536) return false;
 constexpr unsigned char expected[] = {
  0x6d,0x85,0xe3,0x14,0x1b,0xcd,0x6b,0x50,0x8f,0x3e,
  0x85,0x3b,0xab,0x50,0x8c,0xc4,0x07,0x27,0x8e,0xac
 };
 for(unsigned i=0;i<h.e_phnum;++i) {
  Elf64_Phdr p{};
  if(!m.read(base+h.e_phoff+i*sizeof p,&p,sizeof p) || p.p_type != PT_NOTE ||
     p.p_memsz > 65536 || p.p_vaddr > (1ULL<<32)) continue;
  for(uint64_t at=0;at+12<=p.p_memsz;) {
   uint32_t n[3]{};
   if(!m.read(base+p.p_vaddr+at,n,sizeof n)) break;
   const uint64_t name=(uint64_t(n[0])+3)&~3ULL, desc=(uint64_t(n[1])+3)&~3ULL;
   if(name+desc+12 > p.p_memsz-at) break;
   char tag[4]{}; unsigned char id[20]{};
   if(n[2]==NT_GNU_BUILD_ID && n[0]==4 && n[1]==20 &&
      m.read(base+p.p_vaddr+at+12,tag,4) && !std::memcmp(tag,"GNU",4) &&
      m.read(base+p.p_vaddr+at+12+name,id,20)) {
    return !std::memcmp(id,expected,sizeof expected);
   }
   at += 12+name+desc;
  }
 }
 return false;
}
bool codeMatches(Memory& m, uintptr_t base) {
 for(const auto& e:entries) {
  uint32_t words[2]{};
  if(!m.read(base+e.rva,words,sizeof words) || words[0]!=e.first || words[1]!=e.second) return false;
 }
 for(auto rva:ordinaryFlags) {
  uint8_t flag=0;
  if(!m.read(base+rva,&flag,1) || flag==1) return false;
 }
 return true;
}
bool syncCodeMatches(Memory& m,uintptr_t base) {
 for(const auto& e:syncEntries) {
  uint32_t words[2]{};
  if(!m.read(base+e.rva,words,sizeof words) || words[0]!=e.first || words[1]!=e.second) return false;
 }
 for(auto rva:syncOrdinaryFlags) {
  uint8_t flag=0;
  if(!m.read(base+rva,&flag,1) || flag==1) return false;
 }
 return true;
}
bool teammateCodeMatches(Memory& m,uintptr_t base) {
 for(const auto& e:teammateEntries) {
  uint32_t words[2]{};
  if(!m.read(base+e.rva,words,sizeof words) || words[0]!=e.first || words[1]!=e.second)return false;
 }
 for(auto rva:teammateFlags) {
  uint8_t flag=0;
  if(!m.read(base+rva,&flag,1) || flag!=0)return false;
 }
 return true;
}
bool finite(Vec3 p) {
 return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z) &&
        std::fabs(p.x)<100000.f && std::fabs(p.y)<100000.f && std::fabs(p.z)<100000.f;
}
struct Session {
 uintptr_t base=0,root=0,world=0,manager=0,lua=0,sceneManager=0,entities=0;
 uint32_t scene=0;
 bool operator==(const Session& x) const {
  return base==x.base && root==x.root && world==x.world && manager==x.manager &&
         lua==x.lua && sceneManager==x.sceneManager && entities==x.entities && scene==x.scene;
 }
};
struct Context { Session session; uintptr_t avatar=0; Vec3 position{}; };
bool sameSession(Memory& m,const Session& s) {
 uint8_t transmitting=1;
 return s.base && pointer(m,s.base+globalsRva)==s.root &&
        pointer(m,s.root+0x9070)==s.world && pointer(m,s.root+0xace0)==s.manager &&
        pointer(m,s.root+0x8c40)==s.sceneManager && pointer(m,s.manager+0x68)==s.lua &&
        pointer(m,s.world+0x1b8)==s.entities && m.value<uint32_t>(s.sceneManager+0x208)==s.scene &&
        m.read(s.manager+0x22d,&transmitting,1) && !transmitting;
}
bool context(Memory& m,uintptr_t base,Context& c) {
 auto& s=c.session; s.base=base;
 s.root=pointer(m,base+globalsRva);
 s.world=pointer(m,s.root+0x9070);
 s.manager=pointer(m,s.root+0xace0);
 s.lua=pointer(m,s.manager+0x68);
 s.sceneManager=pointer(m,s.root+0x8c40);
 s.entities=pointer(m,s.world+0x1b8);
 s.scene=m.value<uint32_t>(s.sceneManager+0x208);
 if(!s.scene || !CurrentComponents::classIs(m,s.world,"LFEMMJADHPE") ||
    !CurrentComponents::classIs(m,s.manager,"ActorManager") ||
    !CurrentComponents::classIs(m,s.lua,"MoleMoleActorManagerILuaActorManagerBridge") ||
    !CurrentComponents::classIs(m,s.entities,"Dictionary`2") || !object(m,s.sceneManager) ||
    !sameSession(m,s)) return false;
 const auto environment=pointer(m,s.lua+0x10);
 if(!environment || !pointer(m,environment+0x18) || !pointer(m,environment+0x48)) return false;
 c.avatar=((uintptr_t(*)(void*))(base+0xabac65c))(nullptr)&0x00ffffffffffffffULL;
 if(!CurrentComponents::classIs(m,c.avatar,"PECHLEKMHDF") || !m.value<uint32_t>(c.avatar+0x3f4)) return false;
 c.position=((Vec3(*)(uintptr_t,void*))(base+0x9547ae8))(c.avatar,nullptr);
 return finite(c.position) && sameSession(m,s);
}
// Exact UInt32-key / reference-value layout verified in TryGetValue at 0x7fdb11c.
// Null comparer uses its bounded bucket walk. A non-null comparer may use another
// hash, so only this explicit creation request scans active entry keys in bounded
// chunks. No guessed generic ABI, virtual comparer call, or idle table scan.
uintptr_t configuration(Memory& m,uintptr_t dictionary,uint32_t id,std::string& error) {
 error="怪物配置库尚未加载，或布局不符合已核对版本";
 if(!CurrentComponents::classIs(m,dictionary,"Dictionary`2")) return 0;
 uintptr_t comparerRaw=0;
 if(!m.read(dictionary+0x20,&comparerRaw,sizeof comparerRaw)) return 0;
 const auto comparer=comparerRaw&0x00ffffffffffffffULL;
 const auto buckets=pointer(m,dictionary+0x30), values=pointer(m,dictionary+0x28);
 const auto count=m.value<uint64_t>(buckets+0x18), capacity=m.value<uint64_t>(values+0x18);
 if(!buckets || !values || !count || count>1048576 || !capacity || capacity>1048576) return 0;
 auto stable=[&] {
  return pointer(m,dictionary+0x28)==values && pointer(m,dictionary+0x30)==buckets &&
         pointer(m,dictionary+0x20)==comparer;
 };
 if(comparer) {
  struct Row { int32_t hash,next; uint32_t key,padding; uintptr_t value; };
  static_assert(sizeof(Row)==24,"Verified UInt32/reference dictionary entry");
  std::array<Row,1024> rows{};
  for(uint64_t start=0;start<capacity;start+=rows.size()) {
   const size_t length=static_cast<size_t>(std::min<uint64_t>(rows.size(),capacity-start));
   if(!m.read(values+0x20+start*sizeof(Row),rows.data(),length*sizeof(Row))) {
    error="怪物配置读取失败，未调用实体生成"; return 0;
   }
   for(size_t i=0;i<length;++i) if(rows[i].hash>=0 && rows[i].key==id) {
    const auto found=rows[i].value&0x00ffffffffffffffULL;
    Row again{};
    if(m.read(values+0x20+(start+i)*sizeof(Row),&again,sizeof again) &&
       again.hash>=0 && again.key==id && again.value==rows[i].value &&
       object(m,found) && stable()) return found;
    error="怪物配置在读取期间变化，未调用实体生成"; return 0;
   }
  }
  error=stable()?"没有找到这个怪物配置 ID":"怪物配置库在读取期间变化";
  return 0;
 }
 const uint32_t hash=id&0x7fffffffu;
 int32_t bucket=0;
 if(!m.read(buckets+0x20+(hash%count)*4,&bucket,sizeof bucket)) return 0;
 if(bucket==0) {error="没有找到这个怪物配置 ID";return 0;}
 if(bucket<0) return 0;
 int32_t index=bucket-1;
 for(unsigned steps=0;index>=0 && steps<128;++steps) {
  if(uint64_t(index)>=capacity) return 0;
  const auto row=values+0x20+uint64_t(index)*24;
  if(m.value<int32_t>(row)==int32_t(hash) && m.value<uint32_t>(row+8)==id) {
   const auto found=pointer(m,row+16);
   return object(m,found) && stable() ? found : 0;
  }
  if(!m.read(row+4,&index,sizeof index)) return 0;
 }
 error=index<0 && stable()?"没有找到这个怪物配置 ID":"怪物配置索引链过长或已变化，未调用实体生成";
 return 0;
}
uintptr_t managedAlias(uintptr_t base,const std::string& alias) {
 return ((uintptr_t(*)(void*,const char*,void*))(base+0x8ed74ac))(nullptr,alias.c_str(),nullptr);
}
uint32_t aliasId(const Session& s,uintptr_t alias) {
 return ((uint32_t(*)(uintptr_t,uintptr_t,void*))(s.base+0x9eecc7c))(s.manager,alias,nullptr);
}
uintptr_t entity(const Session& s,uint32_t id) {
 return ((uintptr_t(*)(uintptr_t,uint32_t,void*))(s.base+0x7e7e854))(s.world,id,nullptr)&0x00ffffffffffffffULL;
}
Vec3 entityPosition(const Session& s,uintptr_t object) {
 return ((Vec3(*)(uintptr_t,void*))(s.base+0x9547ae8))(object,nullptr);
}
struct TeammateSample {Teammate summary;uintptr_t object=0;uint64_t guid=0;uint32_t owner=0;Vec3 position{};};
bool activeTeammate(Memory& m,uintptr_t avatar) {
 // The current-player getter at 0x95c8110 checks this exact set of bytes.
 // Their obfuscated names are not interpreted as authority or rewritten.
 std::array<uint8_t,0x1d7> bytes{};
 if(!pointer(m,avatar+0x118) || !m.read(avatar+0x328,bytes.data(),bytes.size()))return false;
 auto at=[&](size_t offset){return bytes[offset-0x328];};
 return at(0x4fe)==1 && at(0x328)==1 && at(0x38a)==0 && at(0x4f5)==0 &&
        at(0x45a)==0 && at(0x409)==0 && at(0x400)==1 && (at(0x38b)&1)!=0;
}
void eraseAlias(const Session& s,uintptr_t alias) {
 ((void(*)(uintptr_t,uintptr_t,void*))(s.base+0x9ee9a60))(s.manager,alias,nullptr);
}
struct Owned {
 std::string alias;
 Request request;
 uint32_t id=0;
 uintptr_t pointer=0;
 bool confirmed=false,clear=false,removing=false,timedOut=false;
 bool syncHandled=false,syncAttempted=false,syncCalled=false,syncArmed=false,syncGuardAtCreate=false;
 bool syncLifecycle=false,autoRecycle=false;
 uint64_t loopRun=0;
 Vec3 spawnPosition{};
 Clock::time_point created{},removeAt{};
};
struct Batch {
 bool active=false;
 Request request;
 uint64_t generation=0,loopRun=0,cancelSerial=0;
 std::vector<TeammateSample> targets;
 size_t index=0;
 unsigned submitted=0,failed=0;
 std::string lastError;
 Clock::time_point next{};
};
struct Native {
 // Kernel-checked reads fail on stale mappings; no maps scan or unchecked memcpy.
 Memory memory;
 Session session;
 bool haveSession=false,wasAllowed=false;
 uint64_t stopSeen=0,sequence=0;
 std::vector<Owned> owned;
 Batch batch;
 size_t cursor=0;
 Clock::time_point next{};
 Clock::time_point teammatesAt{};
};
Native& native() { static Native n; return n; }
std::vector<TeammateSample> collectTeammates(Native& n,const Context& c,std::string& error) {
 error="队友数据尚未就绪";
 auto& m=n.memory;const auto& s=c.session;
 if(!sameSession(m,s))return {};
 if(!teammateCodeMatches(m,s.base)){error="队友数据入口或热修状态不匹配";return {};}
 const auto manager=pointer(m,s.root+0x8c80);
 if(!CurrentComponents::classIs(m,manager,"GEJJFABBMBL"))return {};
 const auto current=pointer(m,manager+0x228),owners=pointer(m,manager+0x320);
 if(!CurrentComponents::classIs(m,current,"Dictionary`2") ||
    !CurrentComponents::classIs(m,owners,"Dictionary`2"))return {};
 struct CurrentRow {int32_t hash,next;uint32_t playerKey,padding;uintptr_t object;};
 struct OwnerRow {int32_t hash,next;uint64_t guid;uint32_t owner,padding;};
 static_assert(sizeof(CurrentRow)==24 && sizeof(OwnerRow)==24,"Verified current/owner dictionary rows");
 const auto currentEntries=pointer(m,current+0x28),ownerEntries=pointer(m,owners+0x10);
 uint32_t currentCount=0,ownerCount=0,currentVersion=0,ownerVersion=0,selfId=0;
 uint64_t selfGuid=0,currentCapacity=0,ownerCapacity=0;
 if(!m.read(current+0x3c,&currentCount,4) || !m.read(current+0x40,&currentVersion,4) ||
    !m.read(owners+0x3c,&ownerCount,4) || !m.read(owners+0x40,&ownerVersion,4) ||
    !m.read(currentEntries+0x18,&currentCapacity,8) || !m.read(ownerEntries+0x18,&ownerCapacity,8) ||
    !currentCount || currentCount>64 || currentCount>currentCapacity ||
    !ownerCount || ownerCount>256 || ownerCount>ownerCapacity ||
    !m.read(c.avatar+0x558,&selfGuid,8) || !selfGuid ||
    !m.read(c.avatar+0x3f4,&selfId,4) || !selfId)return {};
 std::array<CurrentRow,64> players{};
 std::array<OwnerRow,256> ownerRows{};
 if(!m.read(currentEntries+0x20,players.data(),currentCount*sizeof(CurrentRow)) ||
    !m.read(ownerEntries+0x20,ownerRows.data(),ownerCount*sizeof(OwnerRow)))return {};
 auto ownerOf=[&](uint64_t guid) {
  uint32_t owner=0;
  for(uint32_t i=0;i<ownerCount;++i)if(ownerRows[i].hash>=0 && ownerRows[i].guid==guid) {
   if(owner && owner!=ownerRows[i].owner)return uint32_t(0);
   owner=ownerRows[i].owner;
  }
  return owner;
 };
 const auto selfOwner=ownerOf(selfGuid);
 if(!selfOwner || entity(s,selfId)!=c.avatar)return {};
 auto stable=[&] {
  uint32_t cv=0,ov=0,cc=0,oc=0;
  return sameSession(m,s) && pointer(m,s.root+0x8c80)==manager &&
         pointer(m,manager+0x228)==current && pointer(m,manager+0x320)==owners &&
         pointer(m,current+0x28)==currentEntries && pointer(m,owners+0x10)==ownerEntries &&
         m.read(current+0x40,&cv,4) && cv==currentVersion &&
         m.read(owners+0x40,&ov,4) && ov==ownerVersion &&
         m.read(current+0x3c,&cc,4) && cc==currentCount &&
         m.read(owners+0x3c,&oc,4) && oc==ownerCount &&
         m.value<uint64_t>(c.avatar+0x558)==selfGuid && m.value<uint32_t>(c.avatar+0x3f4)==selfId;
 };
 std::vector<TeammateSample> result;
 for(uint32_t i=0;i<currentCount;++i) {
  const auto p=players[i].object&0x00ffffffffffffffULL;
  if(players[i].hash<0 || !p || p==c.avatar || !CurrentComponents::classIs(m,p,"PECHLEKMHDF"))continue;
  const auto id=m.value<uint32_t>(p+0x3f4);
  const auto guid=m.value<uint64_t>(p+0x558);
  const auto owner=ownerOf(guid);
  if(!id || id==selfId || !guid || guid==selfGuid || !owner || owner==selfOwner ||
     !activeTeammate(m,p) || entity(s,id)!=p)continue;
  const auto position=entityPosition(s,p);
  if(!finite(position) || m.value<uint32_t>(p+0x3f4)!=id ||
     m.value<uint64_t>(p+0x558)!=guid || !activeTeammate(m,p) || !stable())continue;
  const float dx=position.x-c.position.x,dy=position.y-c.position.y,dz=position.z-c.position.z;
  const float distance=std::sqrt(dx*dx+dy*dy+dz*dz);
  if(!std::isfinite(distance) || std::any_of(result.begin(),result.end(),
      [&](const TeammateSample& item){return item.summary.entityId==id;}))continue;
  result.push_back({{id,distance},p,guid,owner,position});
 }
 if(!stable()) {error="队友列表在读取期间变化";return {};}
 std::sort(result.begin(),result.end(),[](const TeammateSample& a,const TeammateSample& b){
  return a.summary.distance==b.summary.distance ? a.summary.entityId<b.summary.entityId :
         a.summary.distance<b.summary.distance;
 });
 error=result.empty()?"当前场景没有可用的队友角色":"";
 return result;
}
void publishTeammates(Native& n,const Context& c,bool force=false) {
 const auto now=Clock::now();
 if(!force && now<n.teammatesAt)return;
 n.teammatesAt=now+std::chrono::milliseconds(500);
 std::string error;
 const auto samples=collectTeammates(n,c,error);
 std::vector<Teammate> list;list.reserve(samples.size());
 for(const auto& sample:samples)list.push_back(sample.summary);
 auto& sh=shared();std::lock_guard<std::mutex> lock(sh.mutex);
 sh.value.teammates=std::move(list);sh.value.teammateMessage=error;
}
bool targetPosition(Native& n,const Context& c,const Request& request,TeammateSample& target,std::string& error) {
 if(request.target==Target::Self) {
  target={{n.memory.value<uint32_t>(c.avatar+0x3f4),0},c.avatar,
          n.memory.value<uint64_t>(c.avatar+0x558),0,entityPosition(c.session,c.avatar)};
  error="当前角色位置不可用";
  return target.summary.entityId && finite(target.position) && sameSession(n.memory,c.session);
 }
 const auto samples=collectTeammates(n,c,error);
 {
  auto& sh=shared();std::lock_guard<std::mutex> lock(sh.mutex);
  sh.value.teammates.clear();
  sh.value.teammateMessage=error;
  for(const auto& sample:samples)sh.value.teammates.push_back(sample.summary);
 }
 for(const auto& sample:samples)if(!request.teammateEntityId ||
                                  sample.summary.entityId==request.teammateEntityId) {
  target=sample;return true;
 }
 if(!samples.empty())error="指定队友已离开、切换角色或当前不可用";
 return false;
}
void publish(Native& n,bool supported,bool ready,bool allowed,const std::string& message={}) {
 auto& s=shared(); std::lock_guard<std::mutex> lock(s.mutex);
 const bool becameReady=ready && allowed && !s.value.sceneReady;
 s.value.supported=supported;
 s.value.sceneReady=ready && allowed;
 s.value.owned=static_cast<unsigned>(n.owned.size());
 s.value.loopActive=s.loop.active();s.value.loopPerSecond=s.loop.rate();
 s.value.batchActive=n.batch.active;
 s.value.busy=s.layoutActive || n.batch.active || !s.queue.empty() || std::any_of(n.owned.begin(),n.owned.end(),
  [](const Owned& o){return o.removing || (!o.timedOut && (o.clear || !o.confirmed));});
 if(!message.empty()) s.value.message=message;
 else if(becameReady) s.value.message="场景已就绪，可以输入配置 ID 生成";
}
void invalidate(Native& n,const char* why) {
 n.haveSession=false; n.owned.clear(); n.cursor=0;n.batch={};
 auto& s=shared(); std::lock_guard<std::mutex> lock(s.mutex);
 cancelLoop(s,why);
 ++s.generation; s.queue.cancel(); s.value.sceneReady=false;
 s.value.owned=0; s.value.busy=false; s.value.lastEntityId=0; s.value.message=why;
 s.value.lastSyncEntityId=0; s.value.lastSyncMessage.clear();
 s.value.teammates.clear();s.value.teammateMessage=why;s.value.targetEntityId=0;
}
void failLoop(Native& n,const std::string& reason,uint64_t run=0) {
 auto& s=shared();std::lock_guard<std::mutex> lock(s.mutex);
 if(!run || s.loop.current(s.generation,run))cancelLoop(s,reason);
 (void)n;
}
void markClearAll(Native& n) {
 for(auto& o:n.owned) {o.clear=true;o.autoRecycle=false;}
}
std::string create(Native& n,const Context& c,const Request& r,uint64_t generation,uint64_t loopRun=0,
                   const TeammateSample* expected=nullptr,uint64_t cancelSerial=0) {
 auto& m=n.memory; const auto& s=c.session;
 if(!sameSession(m,s)) return "场景已变化，生成已取消";
 uintptr_t config=0;
 std::string configError;
 if(r.kind==Kind::Monster) {
  config=configuration(m,pointer(m,s.root+0xc178),r.configId,configError);
  if(!config) return configError;
 }
 else config=((uintptr_t(*)(uint32_t,bool,void*))(s.base+0xa386d58))(r.configId,true,nullptr);
 if(!object(m,config)) return "配置 ID 无效或对应配置库尚未加载";
 TeammateSample target;std::string targetError;
 if(!targetPosition(n,c,r,target,targetError)) {
  auto& sh=shared();std::lock_guard<std::mutex> lock(sh.mutex);sh.value.targetEntityId=0;
  return targetError+"，未创建实体";
 }
 if(expected && (target.summary.entityId!=expected->summary.entityId || target.object!=expected->object ||
                 target.guid!=expected->guid || target.owner!=expected->owner))
  return "本轮目标队友的身份或归属已变化，跳过该目标";
 Vec3 at=r.absolutePosition?Vec3{r.offsetX,r.offsetY,r.offsetZ}:Vec3{target.position.x+r.offsetX,target.position.y+r.offsetY,target.position.z+r.offsetZ};
 if(!finite(at) || !sameSession(m,s)) return "场景或坐标已变化，生成已取消";
 // A process/session/counter prefix plus an alias lookup prevents overwriting game-owned bindings.
 char name[112]{};
 const auto epoch=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now().time_since_epoch()).count();
 std::snprintf(name,sizeof name,"__modglass_spawn_%ld_%llx_%llx",long(getpid()),
               static_cast<unsigned long long>(epoch),static_cast<unsigned long long>(++n.sequence));
 Owned item; item.alias=name; item.request=r; item.created=Clock::now(); item.spawnPosition=at;
 item.loopRun=loopRun;
 item.syncGuardAtCreate=r.syncNetwork && Detail::syncCandidate(r.kind,r.configId) && syncCodeMatches(m,s.base);
 const auto alias=managedAlias(s.base,item.alias);
 if(!CurrentComponents::classIs(m,alias,"String") || !sameSession(m,s))
  return "生成别名或场景不可用，未创建实体";
 if(aliasId(s,alias)!=0 || !sameSession(m,s)) return "生成别名不可用，未创建实体";
 if(r.target==Target::Teammate) {
  auto exact=r;exact.teammateEntityId=target.summary.entityId;
  TeammateSample refreshed;
  if(!targetPosition(n,c,exact,refreshed,targetError) || refreshed.object!=target.object ||
     refreshed.guid!=target.guid || refreshed.owner!=target.owner)
   return "目标队友或归属在生成前变化，未创建实体";
  target=refreshed;
  at={target.position.x+r.offsetX,target.position.y+r.offsetY,target.position.z+r.offsetZ};
  if(!finite(at))return "目标队友位置无效，未创建实体";
  item.spawnPosition=at;
 }
 if(entity(s,target.summary.entityId)!=target.object ||
    m.value<uint32_t>(target.object+0x3f4)!=target.summary.entityId ||
    (r.target==Target::Teammate &&
      (m.value<uint64_t>(target.object+0x558)!=target.guid || !activeTeammate(m,target.object))) ||
    !sameSession(m,s))
  return "目标角色在生成前变化，未创建实体";
 {
  auto& sh=shared(); std::lock_guard<std::mutex> lock(sh.mutex);
  if(generation!=sh.generation || n.stopSeen!=sh.stopSerial || cancelSerial!=sh.batchCancelSerial ||
     (loopRun && !sh.loop.current(generation,loopRun)))return "生成请求已取消";
  sh.value.targetEntityId=target.summary.entityId;
 }
 // Reserve tracking before the call so a managed exception cannot silently lose a partial creation.
 n.owned.push_back(item);
 if(r.kind==Kind::Monster) {
  using Call=void(*)(uintptr_t,uintptr_t,uint32_t,uint32_t,Vec3,float,uint32_t,float,bool,uintptr_t,void*);
  ((Call)(s.base+0x9ee44ec))(s.manager,alias,r.configId,0,at,r.yaw,0,1.f,false,0,nullptr);
 } else {
  using Call=void(*)(uintptr_t,uintptr_t,uint32_t,Vec3,Vec3,void*);
  ((Call)(s.base+0x9eea8fc))(s.manager,alias,r.configId,at,{0,r.yaw,0},nullptr);
 }
 if(!sameSession(m,s)) return "生成期间场景变化，等待重新确认场景";
 n.owned.back().id=aliasId(s,alias);
 return "已调用创建，正在回读实体；尚未确认生成成功";
}
bool syncContext(Memory& m,const Session& s,uintptr_t& manager) {
 manager=pointer(m,s.root+0xa660);
 const auto sender=pointer(m,s.root+0x8e80), regions=pointer(m,s.root+0x120f0),
            data=pointer(m,s.root+0x9200);
 uint8_t connected=0;
 return CurrentComponents::classIs(m,manager,"FFEPBPOKDNF") &&
        CurrentComponents::classIs(m,sender,"DHABIHPMOAH") &&
        CurrentComponents::classIs(m,regions,"IAGCEPHNONO") &&
        CurrentComponents::classIs(m,data,"PIDAHDPFKBG") &&
        object(m,pointer(m,sender+0x38)) && m.read(sender+0xd1,&connected,1) && connected==1 &&
        object(m,pointer(m,regions+0x50)) && object(m,pointer(m,data+0x10)) &&
        object(m,pointer(m,s.root+0xbf80)) && object(m,pointer(m,s.root+0x3610)) &&
        sameSession(m,s);
}
void callSkillCreate(const Session& s,uintptr_t manager,uintptr_t gadget) {
 using Call=void(*)(uintptr_t,uintptr_t,void*);
 ((Call)(s.base+0x919b740))(manager,gadget,nullptr);
}
// Kernel-checked scalar writes only; no object references or runtime IDs are changed.
bool writeSyncValue(Memory& m,uintptr_t address,const void* bytes,size_t length) {
 std::array<unsigned char,16> check{};
 return length<=check.size() && m.write(address,bytes,length) &&
        m.read(address,check.data(),length) && !std::memcmp(bytes,check.data(),length);
}
void rememberSyncResult(const Owned& o,const std::string& message) {
 if(message.empty()) return;
 auto& sh=shared(); std::lock_guard<std::mutex> lock(sh.mutex);
 sh.value.lastSyncEntityId=o.id; sh.value.lastSyncMessage=message;
}
std::string notifyNetworkOnce(Native& n,Owned& o) {
 if(!o.request.syncNetwork || o.syncHandled) return {};
 auto& m=n.memory; const auto& s=n.session;
 auto live=[&] {
  return sameSession(m,s) && entity(s,o.id)==o.pointer &&
         Detail::sameIdentity(o.pointer,o.pointer,o.id,m.value<uint32_t>(o.pointer+0x3f4),
                              o.request.configId,m.value<uint32_t>(o.pointer+0x448));
 };
 o.syncHandled=true;
 if(o.request.kind==Kind::Monster)
  return "已生成本地怪物；没有已核对的怪物通知入口，本次同步失败";
 if(!Detail::syncCandidate(o.request.kind,o.request.configId) || o.clear || !o.confirmed ||
    !n.wasAllowed || !live()) return "保留本地实体；本次未调用创建通知";
 {
  auto& sh=shared(); std::lock_guard<std::mutex> lock(sh.mutex);
  if(sh.stopSerial!=n.stopSeen || sh.queue.clearing()) return "生成已停止或清理已排队，未调用创建通知";
 }
 if(!o.syncGuardAtCreate || !syncCodeMatches(m,s.base))
  return "本地实体已确认；同步入口或热修状态不匹配，未调用创建通知";
 uintptr_t manager=0;
 if(!syncContext(m,s,manager)) return "本地实体已确认；网络管理器尚未就绪，本次未调用创建通知";
 const auto p=o.pointer, klass=pointer(m,p);
 uint8_t authority=0, enabled=0, sent=0;
 if(!CurrentComponents::classIs(m,p,"IEICPOPOLNE") ||
    pointer(m,klass+0x6c0)!=s.base+0x9540934 ||
    pointer(m,klass+0x790)!=s.base+0x9547ae8 ||
    pointer(m,klass+0x990)!=s.base+0x988aef4 ||
    pointer(m,klass+0x700)!=s.base+0x9885284 ||
    pointer(m,klass+0xbe0)!=s.base+0x9887b80 ||
    pointer(m,klass+0x850)!=s.base+0x9886c54 ||
    !m.read(p+0x430,&authority,1) || authority!=1 ||
    !m.read(p+0x5f9,&enabled,1) || enabled!=0 ||
    !m.read(p+0x5fa,&sent,1) || sent!=0)
  return "本地实体已确认；实体通知权限或生命周期标志不符合条件，未调用创建通知";
 std::array<unsigned char,16> original{};
 if(!m.read(p+0x540,original.data(),original.size()))
  return "本地实体已确认；生成位置读取失败，未调用创建通知";
 Vec3 originalPosition{}; std::memcpy(&originalPosition,original.data(),sizeof originalPosition);
 const bool fillPosition=original[12]==0;
 if(original[12]>1 || (original[12]==1 && !finite(originalPosition)) || !finite(o.spawnPosition))
  return "本地实体已确认；生成位置无效，未调用创建通知";
 auto restore=[&] {
  const uint8_t zero=0;
  if(!live()) return false;
  const bool flag=writeSyncValue(m,p+0x5f9,&zero,1);
  if(flag) o.syncArmed=false;
  const bool position=!fillPosition || writeSyncValue(m,p+0x540,original.data(),original.size());
  return flag && position;
 };
 if(fillPosition) {
  auto position=original;
  std::memcpy(position.data(),&o.spawnPosition,sizeof o.spawnPosition);
  position[12]=1;
  if(!live() || !writeSyncValue(m,p+0x540,position.data(),position.size())) {
   const bool restored=restore();
   return restored ? "本地实体已确认；位置写入失败并已回退，未调用创建通知"
                   : "未调用创建通知；同步位置回退未确认，保留记录供清理";
  }
 }
 const uint8_t one=1;
 o.syncArmed=true;
 if(!live() || !writeSyncValue(m,p+0x5f9,&one,1)) {
  const bool restored=restore();
  return restored ? "本地实体已确认；同步标志写入失败并已回退，未调用创建通知"
                  : "未调用创建通知；同步标志回退未确认，保留记录供清理";
 }
 if(!live()) return "场景或实体身份已变化，未调用创建通知；停止操作旧对象";
 // Set before entering a void native call: an exception or silent filter cannot
 // cause an automatic retry. +5fa is lifecycle bookkeeping, never a server ACK.
 o.syncAttempted=true;
 try {
  callSkillCreate(s,manager,p);
 } catch(...) {
  rememberSyncResult(o,"原生创建通知调用异常；结果未确认，本功能不会重试");
  throw;
 }
 o.syncCalled=true;
 if(!live() || !writeSyncValue(m,p+0x5fa,&one,1))
  return "已调用原生创建通知；生命周期标志回读未确认，本功能不会重试";
 o.syncLifecycle=true;
 return "已调用原生创建通知，联机结果待确认";
}
std::string serviceOne(Native& n,uintptr_t avatar) {
 if(n.owned.empty()) return {};
 if(n.cursor>=n.owned.size()) n.cursor=0;
 const size_t index=n.cursor++;
 auto& o=n.owned[index]; auto& m=n.memory; const auto& s=n.session;
 const auto now=Clock::now();
 if(!sameSession(m,s)) return "场景已变化，取消实体操作";
 const auto alias=managedAlias(s.base,o.alias);
 if(!CurrentComponents::classIs(m,alias,"String") || !sameSession(m,s)) return "场景或别名不可用，未执行实体操作";
 const auto bound=aliasId(s,alias);
 if(!sameSession(m,s)) return "场景已变化，取消实体操作";
 auto forget=[&](const char* why,bool failure=false){
  if(o.loopRun && (failure || !o.confirmed))failLoop(n,why,o.loopRun);
  n.owned.erase(n.owned.begin()+index);n.cursor=index;return std::string(why);
 };
 if(o.id && bound!=o.id) return forget("生成别名已变化，停止跟踪该对象",true);
 if(!o.id) {
  if(bound) o.id=bound;
  else if(now-o.created>std::chrono::seconds(10) && !o.timedOut) {
   o.timedOut=true;
   if(o.loopRun)failLoop(n,"循环已停止：未取得生成实体 ID，保留记录",o.loopRun);
   return "未取得生成实体 ID；保留记录，尚未确认创建或清理";
  }
  else return {};
 }
 if(!o.id) return {};
 if(!Detail::localId(o.id)) return forget("返回的实体 ID 不属于已核对的本地类型，未执行清理",true);
 const auto found=entity(s,o.id);
 if(!sameSession(m,s)) return "场景已变化，取消实体操作";
 if(!found) {
  // An unobserved creation may still become visible later. Clearing a pending record
  // must not discard its alias or claim success before this exact entity was observed.
  if(o.removing || o.pointer) {
   if(aliasId(s,alias)!=o.id || !sameSession(m,s)) return forget("生成别名或场景已变化，停止跟踪该对象",true);
   eraseAlias(s,alias);
   if(!sameSession(m,s)) return "清理期间场景已变化，等待重新确认";
   if(aliasId(s,alias)==o.id) {
    if(o.autoRecycle && o.removing && now-o.removeAt>std::chrono::seconds(10))
     failLoop(n,"循环已停止：旧对象已移除但别名清理尚未确认",o.loopRun);
    return "实体已移除，专用别名清理尚未确认";
   }
   if(!sameSession(m,s)) return "清理期间场景已变化，等待重新确认";
   return forget("已确认本功能的实体和专用别名已移除");
  }
  if(now-o.created>std::chrono::seconds(10) && !o.timedOut) {
   o.timedOut=true;
   if(o.loopRun)failLoop(n,"循环已停止：未读到已创建的实体，保留记录",o.loopRun);
   return "创建已调用，但未读到实体；保留记录以便继续检查或清理";
  }
  return {};
 }
 const auto runtime=m.value<uint32_t>(found+0x3f4), config=m.value<uint32_t>(found+0x448);
 if(!o.pointer) {
  if(runtime!=o.id || config!=o.request.configId || found==avatar) {
   if(now-o.created>std::chrono::seconds(10) && !o.timedOut) {
    o.timedOut=true;
    if(o.loopRun)failLoop(n,"循环已停止：实体配置回读不符",o.loopRun);
    return "实体配置回读不符，未确认成功且未执行清理";
   }
   return {};
  }
  o.pointer=found;
 }
 if(!Detail::sameIdentity(o.pointer,found,o.id,runtime,o.request.configId,config))
  return forget("实体身份已变化，停止跟踪且未清理该对象",true);
 if(found==avatar) return forget("当前角色不能作为生成对象清理",true);
 if(!sameSession(m,s)) return "场景已变化，取消实体操作";
 if(o.autoRecycle && o.clear && !o.removing && n.wasAllowed) {
  auto& sh=shared();std::lock_guard<std::mutex> lock(sh.mutex);
  if(!sh.loop.current(sh.generation,o.loopRun) && !sh.queue.clearing() &&
     n.stopSeen==sh.stopSerial) {
   o.clear=false;o.autoRecycle=false;
  }
 }
 if(o.removing) {
  if(now-o.removeAt>std::chrono::seconds(10)) {
   o.removing=false; o.clear=false;
   if(o.autoRecycle)failLoop(n,"循环已停止：旧对象回收尚未确认，请手动检查或清理",o.loopRun);
   return "已提交本地清理，但实体仍可查询；保留记录可重试";
  }
  return {};
 }
 if(o.clear) {
  if(o.syncArmed && !syncCodeMatches(m,s.base))
  {
   if(o.autoRecycle)failLoop(n,"循环已停止：旧对象回收入口或热修状态变化",o.loopRun);
   return "同步实体的生命周期入口或热修状态已变化，暂未提交清理";
  }
  // Miss=1 was recovered from the exact CN field-default record, not declaration order.
  using Remove=void(*)(uintptr_t,uintptr_t,int32_t,bool,void*);
  ((Remove)(s.base+0x7e8be90))(s.world,found,1,false,nullptr);
  o.removing=true; o.removeAt=now;
  return "已提交本功能实体清理，正在确认移除";
 }
 if(!o.confirmed) {
  const auto point=((Vec3(*)(uintptr_t,void*))(s.base+0x9547ae8))(found,nullptr);
  if(!finite(point) || !sameSession(m,s) ||
     !Detail::sameIdentity(o.pointer,found,o.id,m.value<uint32_t>(found+0x3f4),
                           o.request.configId,m.value<uint32_t>(found+0x448))) {
   if(o.loopRun && now-o.created>std::chrono::seconds(10)) {
    o.timedOut=true;failLoop(n,"循环已停止：实体位置或身份回读超时",o.loopRun);
   }
   return {};
  }
  o.confirmed=true; o.timedOut=false;
  {
   auto& sh=shared(); std::lock_guard<std::mutex> lock(sh.mutex);
   sh.value.lastEntityId=o.id;
   if(o.loopRun && sh.loop.run()==o.loopRun)++sh.value.loopCreated;
  }
  const auto syncMessage=notifyNetworkOnce(n,o);
  if(!syncMessage.empty()) {
   rememberSyncResult(o,syncMessage);
   if(o.loopRun && o.request.syncNetwork && !o.syncLifecycle)failLoop(n,syncMessage,o.loopRun);
   return syncMessage;
  }
  return "已回读并确认本地实体；联机同步和掉落未验证";
 }
 if(o.request.syncNetwork && !o.syncHandled) {
  const auto syncMessage=notifyNetworkOnce(n,o);
  rememberSyncResult(o,syncMessage);return syncMessage;
 }
 return {};
}
std::string finishBatch(Native& n,Clock::time_point now,const std::string& reason={}) {
 now=std::max(now,Clock::now());
 const auto& batch=n.batch;
 std::string message=reason.empty()?"本轮已处理完成":reason;
 message+="：已提交 "+std::to_string(batch.submitted)+"/"+std::to_string(batch.targets.size())+
          "，失败或跳过 "+std::to_string(batch.failed);
 if(batch.index<batch.targets.size())
  message+="，未执行 "+std::to_string(batch.targets.size()-batch.index);
 if(!batch.lastError.empty())message+="；"+batch.lastError;
 auto& sh=shared();std::lock_guard<std::mutex> lock(sh.mutex);
 sh.value.batchActive=false;
 sh.value.roundTotal=static_cast<unsigned>(batch.targets.size());
 sh.value.roundProcessed=static_cast<unsigned>(batch.index);
 sh.value.roundSubmitted=batch.submitted;
 sh.value.message=message;
 if(batch.loopRun && sh.loop.current(batch.generation,batch.loopRun) &&
    batch.cancelSerial==sh.batchCancelSerial) {
  if(!batch.submitted)cancelLoop(sh,"循环已停止："+message);
  else {
   sh.loop.finishRound(batch.generation,batch.loopRun,seconds(now));
   sh.value.loopMessage=message+"；等待下一轮";
  }
 }
 n.batch={};
 return message;
}
std::string beginRound(Native& n,const Context& c,const Request& originalRequest,uint64_t generation,
                       uint64_t loopRun=0) {
 Request request=originalRequest;if(loopRun)MojingPorts::adjustSpawn(request);
 auto& sh=shared();uint64_t cancelSerial=0;
 {
  std::lock_guard<std::mutex> lock(sh.mutex);
  if(n.batch.active || generation!=sh.generation || n.stopSeen!=sh.stopSerial ||
     (loopRun && !sh.loop.current(generation,loopRun)))return "生成轮次已取消";
  cancelSerial=sh.batchCancelSerial;
  sh.value.roundTotal=0;sh.value.roundProcessed=0;sh.value.roundSubmitted=0;
 }
 Batch batch;batch.request=request;batch.generation=generation;
 batch.loopRun=loopRun;batch.cancelSerial=cancelSerial;
 std::string error;
 if(request.target==Target::Teammate) {
  const auto samples=collectTeammates(n,c,error);
  for(const auto& sample:samples) {
   if(request.teammateEntityId && sample.summary.entityId!=request.teammateEntityId)continue;
   // A player switching characters can temporarily leave two active entries.
   // One fixed identity per owner receives this round; later joins wait for the next.
   if(std::any_of(batch.targets.begin(),batch.targets.end(),
      [&](const TeammateSample& other){return other.owner==sample.owner;}))continue;
   batch.targets.push_back(sample);
  }
  if(batch.targets.empty())
   return (error.empty()?"指定队友已离开、切换角色或当前不可用":error)+"；本轮未执行";
 } else batch.targets.push_back({});
 if(batch.targets.size()>64)return "本轮队友数量超出已核对上限，未执行";

 {
  std::lock_guard<std::mutex> lock(sh.mutex);
  if(generation!=sh.generation || n.stopSeen!=sh.stopSerial || cancelSerial!=sh.batchCancelSerial ||
     (loopRun && !sh.loop.current(generation,loopRun)))return "生成轮次已取消";
  batch.active=true;n.batch=std::move(batch);
  sh.value.batchActive=true;sh.value.busy=true;
  sh.value.roundTotal=static_cast<unsigned>(n.batch.targets.size());
  sh.value.roundProcessed=0;sh.value.roundSubmitted=0;
  if(loopRun)++sh.value.loopRounds;
 }
 return "本轮目标 "+std::to_string(n.batch.targets.size())+" 名，正在逐个处理";
}
std::string advanceBatch(Native& n,const Context& c,Clock::time_point now) {
 if(!n.batch.active)return {};
 auto& sh=shared();auto& batch=n.batch;
 bool current=false;
 {
  std::lock_guard<std::mutex> lock(sh.mutex);
  current=n.wasAllowed && n.stopSeen==sh.stopSerial && batch.generation==sh.generation &&
          batch.cancelSerial==sh.batchCancelSerial &&
          (!batch.loopRun || sh.loop.current(batch.generation,batch.loopRun));
 }
 if(!current)return finishBatch(n,now,"本轮已取消");
 if(now<batch.next)return {};
 batch.next=now+std::chrono::milliseconds(100);
 auto exact=batch.request;
 const auto& target=batch.targets[batch.index];
 const TeammateSample* expected=nullptr;
 if(exact.target==Target::Teammate) {
  exact.teammateEntityId=target.summary.entityId;expected=&target;
 }
 const auto before=n.owned.size();
 const auto message=create(n,c,exact,batch.generation,batch.loopRun,expected,batch.cancelSerial);
 ++batch.index;
 if(n.owned.size()==before) {++batch.failed;batch.lastError=message;}
 else ++batch.submitted;
 if(batch.index==batch.targets.size())return finishBatch(n,now);
 const auto progress="本轮已处理 "+std::to_string(batch.index)+"/"+std::to_string(batch.targets.size())+
                     "，已提交 "+std::to_string(batch.submitted)+"；"+message;
 {
  std::lock_guard<std::mutex> lock(sh.mutex);
  sh.value.roundProcessed=static_cast<unsigned>(batch.index);sh.value.roundSubmitted=batch.submitted;
  if(batch.loopRun && sh.loop.current(batch.generation,batch.loopRun))sh.value.loopMessage=progress;
 }
 return progress;
}
std::string advanceLoop(Native& n,const Context& c,Clock::time_point now) {
 if(n.batch.active)return {};
 auto& sh=shared();
 Request request;uint64_t generation=0,run=0;
 {
  std::lock_guard<std::mutex> lock(sh.mutex);
  if(!n.wasAllowed || sh.stopSerial!=n.stopSeen || !sh.queue.empty() ||
     !sh.loop.take(sh.generation,seconds(now)))return {};
  request=sh.loop.request();generation=sh.generation;run=sh.loop.run();
 }
 const auto message=beginRound(n,c,request,generation,run);
 if(!n.batch.active)failLoop(n,"循环已停止："+message,run);
 return message;
}
#endif
}

bool enqueue(const Request& request) {
 auto& s=shared(); std::lock_guard<std::mutex> lock(s.mutex);
#if defined(MODGLASS_REGION_GLOBAL) && MODGLASS_REGION_GLOBAL
 (void)request;
 unsupported(); return false;
#else
 if(!s.value.supported || !s.value.sceneReady) {s.value.message="当前版本或场景尚未就绪";return false;}
 if(s.loop.active()||s.layoutActive) {s.value.message="批量或循环生成中，请先停止";return false;}
 if(!s.queue.push(request,s.generation,s.value.owned)) {
  s.value.message="参数无效，或已达到排队／生成数量上限"; return false;
 }
 s.value.busy=true; s.value.message="生成请求已排队"; return true;
#endif
}
bool loadLayoutFile(const std::string& path,Kind kind,bool syncNetwork){
 auto& s=shared();std::lock_guard<std::mutex> lock(s.mutex);
#if defined(MODGLASS_REGION_GLOBAL) && MODGLASS_REGION_GLOBAL
 (void)path;(void)kind;(void)syncNetwork;unsupported();return false;
#else
 if(!s.value.supported||!s.value.sceneReady){s.value.message="场景尚未就绪，未加载布局";return false;}
 if(s.layoutActive||s.loop.active()||!s.queue.empty()){s.value.message="请先等待本轮提交完成或停止循环";return false;}
 if(kind!=Kind::Gadget&&kind!=Kind::Monster)return false;
 std::ifstream file(path,std::ios::binary|std::ios::ate);
 if(!file){s.value.message="无法读取布局文件，请检查路径和游戏进程的读取权限";return false;}
 auto size=file.tellg();
 if(size<=0){s.value.message="布局文件为空";return false;}
 std::string text(size_t(size),'\0');file.seekg(0);
 if(!file.read(text.data(),std::streamsize(text.size()))){s.value.message="布局文件读取不完整";return false;}
 SpawnLayout::Layout layout;
 if(!SpawnLayout::parse(text,layout)){s.value.message="布局格式错误：需要 configid 和完整 xyz 坐标";return false;}
 auto placement=PositionEditor::placement();
 auto preview=PositionEditor::snapshot();
 if(placement.enabled&&(!placement.anchored||!preview.enabled||PositionEditor::now()-preview.time>.5)){
  s.value.message="等待编辑器取得有效相机预览后再生成";return false;
 }
 PositionEditor::select(layout,path);
 s.layout=std::move(layout);s.layoutKind=kind;s.layoutSync=syncNetwork;s.layoutIndex=0;s.layoutGeneration=s.generation;
 s.layoutPlacement=placement;
 s.layoutOrigin=false;s.layoutActive=true;s.value.busy=true;
 s.value.message="布局已加载，等待固定原点并逐点生成："+std::to_string(s.layout.points.size());
 return true;
#endif
}
void stopLayout(){
 auto& s=shared();std::lock_guard<std::mutex> lock(s.mutex);
 s.layoutActive=false;++s.batchCancelSerial;s.value.message="已停止布局生成，已提交的对象保留，可清理";
}
bool enqueueClear() {
 auto& s=shared(); std::lock_guard<std::mutex> lock(s.mutex);
#if defined(MODGLASS_REGION_GLOBAL) && MODGLASS_REGION_GLOBAL
 unsupported(); return false;
#else
 cancelLoop(s,"循环已停止：已请求清理");
 if(!s.value.supported || !s.value.sceneReady) {s.value.message="当前场景尚未就绪，未清理任何实体";return false;}
 s.queue.clearOwned(s.generation); s.value.busy=true;
 s.value.message="已取消待生成请求，排队清理本功能实体"; return true;
#endif
}
bool startLoop(const Request& request,float perSecond) {
 auto& s=shared();std::lock_guard<std::mutex> lock(s.mutex);
#if defined(MODGLASS_REGION_GLOBAL) && MODGLASS_REGION_GLOBAL
 (void)request;(void)perSecond;unsupported();return false;
#else
 if(!s.value.supported || !s.value.sceneReady) {
  s.value.loopMessage="当前版本或场景尚未就绪，未开始循环";return false;
 }
 if(!s.queue.empty() || s.value.busy) {
  s.value.loopMessage="请等待当前生成或清理完成后再开始循环";return false;
 }
 if(!s.loop.start(request,perSecond,s.generation,seconds(Clock::now()))) {
  s.value.loopMessage="循环已在运行，或参数无效；频率范围为每秒 0.2 至 10 轮";return false;
 }
 s.value.loopActive=true;s.value.loopPerSecond=perSecond;s.value.loopCreated=0;s.value.loopRounds=0;
 s.value.loopMessage="循环已开始，等待游戏线程";return true;
#endif
}
bool setLoopRate(float perSecond) {
 auto& s=shared();std::lock_guard<std::mutex> lock(s.mutex);
#if defined(MODGLASS_REGION_GLOBAL) && MODGLASS_REGION_GLOBAL
 (void)perSecond;unsupported();return false;
#else
 if(!s.loop.setRate(perSecond,seconds(Clock::now())))return false;
 s.value.loopPerSecond=perSecond;s.value.loopMessage="循环频率已更新，不补发等待期间的次数";return true;
#endif
}
void stopLoop() {
 auto& s=shared();std::lock_guard<std::mutex> lock(s.mutex);
 s.queue.cancel();
 cancelLoop(s,"循环已停止；保留已生成对象和已提交的清理");
}
Snapshot snapshot() {
 auto& s=shared(); std::lock_guard<std::mutex> lock(s.mutex);
#if defined(MODGLASS_REGION_GLOBAL) && MODGLASS_REGION_GLOBAL
 unsupported();
#endif
 return s.value;
}
void stop() {
 auto& s=shared(); std::lock_guard<std::mutex> lock(s.mutex);
 cancelLoop(s,"循环已停止：生成功能已停用");
 s.queue.cancel(); ++s.stopSerial; ++s.generation; s.value.sceneReady=false;
 s.value.busy=s.value.owned!=0;
 s.value.message=s.value.owned ? "已取消生成，等待游戏线程清理本功能实体" : "生成已停止";
}
void tick(uintptr_t base,bool allowed) {
#if defined(MODGLASS_REGION_GLOBAL) && MODGLASS_REGION_GLOBAL
 (void)base; (void)allowed;
 // The global translation unit contains no CN native code, reads, or polling.
 return;
#else
 auto& n=native(); auto& m=n.memory; auto& sh=shared();
 const auto now=Clock::now();
 bool queued=false,stopChanged=false,loopDue=false;
 {
  std::lock_guard<std::mutex> lock(sh.mutex);
  queued=!sh.queue.empty(); stopChanged=n.stopSeen!=sh.stopSerial;
  n.stopSeen=sh.stopSerial;
  if(!allowed) {
   sh.queue.cancel();sh.value.sceneReady=false;
   cancelLoop(sh,"循环已停止：生成功能未启用");
  }
  loopDue=!n.batch.active && sh.loop.due(sh.generation,seconds(now));
 }
 if(stopChanged || (!allowed&&n.wasAllowed)) {
  markClearAll(n);
  n.next={};
 }
 n.wasAllowed=allowed;
 bool cancelBatch=false;
 {
  std::lock_guard<std::mutex> lock(sh.mutex);
  cancelBatch=n.batch.active && (!allowed || n.batch.generation!=sh.generation ||
              n.batch.cancelSerial!=sh.batchCancelSerial ||
              (n.batch.loopRun && !sh.loop.current(n.batch.generation,n.batch.loopRun)));
 }
 if(cancelBatch) {finishBatch(n,now,"本轮已取消");n.next={};}
 // Cheap generation checks run before throttling, so a short transmit cannot carry queued work over.
 if(n.haveSession && (!sameSession(m,n.session) || n.session.base!=base))
  invalidate(n,"场景已变化：已取消请求并停止跟踪旧场景对象");
 const bool batchDue=n.batch.active && now>=n.batch.next;
 if(now<n.next && !queued && !stopChanged && !loopDue && !batchDue) return;
 n.next=now+std::chrono::milliseconds(n.owned.empty()?250:100);
 if(!allowed && n.owned.empty()) {publish(n,false,false,false);return;}
 if(!m.available()) {
  failLoop(n,"循环已停止：内存读取接口不可用");
  if(n.batch.active)finishBatch(n,now,"读取接口不可用，取消本轮");
  publish(n,false,false,allowed,"内存读取接口不可用，未执行实体生成或清理"); return;
 }
 if(!build(m,base)) {
  if(n.haveSession) invalidate(n,"国服版本不匹配，已取消生成与清理");
  publish(n,false,false,allowed,"仅支持已核对的国服 6d85 版本"); return;
 }
 if(!codeMatches(m,base)) {
  failLoop(n,"循环已停止：入口指令或热修状态不匹配");
  if(n.batch.active)finishBatch(n,now,"入口状态变化，取消本轮");
  publish(n,false,false,allowed,"入口指令或热修状态不匹配，未执行生成与清理");
  std::lock_guard<std::mutex> lock(sh.mutex); sh.queue.cancel(); return;
 }
 Context c;
 try {
  if(!context(m,base,c)) {
   if(n.haveSession && !sameSession(m,n.session))
    invalidate(n,"场景正在切换，已取消待执行请求");
   else {
    // A temporary avatar/position/Lua readiness failure is not a new scene.
    // Preserve identity-checked ownership so cleanup can resume when ready.
    std::lock_guard<std::mutex> lock(sh.mutex); sh.queue.cancel();
    cancelLoop(sh,"循环已停止：角色、场景或 Lua 管理器尚未就绪");
    n.batch={};
    sh.value.teammates.clear();sh.value.teammateMessage="角色或场景尚未就绪";
   }
   publish(n,true,false,allowed,"等待角色、场景和 Lua 实体管理器就绪；保留同场景生成记录"); return;
  }
  if(!n.haveSession || !(n.session==c.session)) {
   if(n.haveSession) invalidate(n,"场景已变化，已取消待执行请求");
   n.session=c.session; n.haveSession=true;
   std::lock_guard<std::mutex> lock(sh.mutex);
   cancelLoop(sh,"循环已停止：场景身份已更新");
   ++sh.generation; sh.queue.cancel();
  }
  std::string message=serviceOne(n,c.avatar);
  const size_t layoutStart=n.owned.size();
  while(true){
  Request layoutRequest;uint64_t layoutGeneration=0,layoutCancel=0;bool layoutDue=false;
  {
   std::lock_guard<std::mutex> lock(sh.mutex);
   if(sh.layoutActive&&sh.layoutGeneration==sh.generation&&allowed){
    if(sh.layoutPlacement.enabled&&!PositionEditor::matches(sh.layoutPlacement,c.session.world,c.session.scene)){
     sh.layoutActive=false;message="编辑器场景已变化，请重新预览";break;
    }
    if(!sh.layoutOrigin){sh.origin={c.position.x,c.position.y,c.position.z};sh.layoutOrigin=true;}
    if(sh.layoutIndex<sh.layout.points.size()){
     auto p=sh.layout.points[sh.layoutIndex];
     layoutRequest.configId=sh.layout.id;layoutRequest.kind=sh.layoutKind;layoutRequest.syncNetwork=sh.layoutSync;layoutRequest.absolutePosition=true;
     layoutRequest.offsetX=sh.origin.x+p.x;layoutRequest.offsetY=sh.origin.y+p.y;layoutRequest.offsetZ=sh.origin.z+p.z;
     if(sh.layoutPlacement.enabled){
      auto placed=PositionEditor::place(p,sh.layoutPlacement);
      layoutRequest.offsetX=placed.x;layoutRequest.offsetY=placed.y;layoutRequest.offsetZ=placed.z;
     }
     layoutGeneration=sh.generation;layoutCancel=sh.batchCancelSerial;layoutDue=true;
    }
   }
  }
  if(!layoutDue)break;
  if(layoutDue){
   size_t before=n.owned.size();
   auto result=create(n,c,layoutRequest,layoutGeneration,0,nullptr,layoutCancel);
   std::lock_guard<std::mutex> lock(sh.mutex);
   if(!sh.layoutActive||sh.layoutGeneration!=layoutGeneration||sh.batchCancelSerial!=layoutCancel){
    message="布局生成已停止，已提交的对象保留";
   }else if(n.owned.size()==before){sh.layoutActive=false;message="布局已停止："+result;}
   else{
    ++sh.layoutIndex;sh.layoutActive=sh.layoutIndex<sh.layout.points.size();
    message="布局提交 "+std::to_string(sh.layoutIndex)+"/"+std::to_string(sh.layout.points.size())+
      (sh.layoutActive?"":"；等待实体回读确认");
   }
  }
  }
  if(n.owned.size()>layoutStart){
   const size_t submitted=n.owned.size()-layoutStart;n.cursor=layoutStart;
   for(size_t i=0;i<submitted&&sameSession(m,n.session);++i)serviceOne(n,c.avatar);
  }
  if(allowed)publishTeammates(n,c);
  Detail::QueuedRequest job;
  bool haveJob=false;
  {
   std::lock_guard<std::mutex> lock(sh.mutex);
   if(allowed && sh.stopSerial==n.stopSeen && (!n.batch.active || sh.queue.clearing()))
    haveJob=sh.queue.pop(sh.generation,job);
  }
  if(haveJob && sameSession(m,n.session)) {
   if(job.clear) {
    n.batch={};
    markClearAll(n);
    message=n.owned.empty()?"没有本功能持有的实体":"正在清理本功能持有的实体";
   } else {
    // The request was captured with this generation; revalidate immediately before native mutation.
    bool current=false;
    {std::lock_guard<std::mutex> lock(sh.mutex);current=job.generation==sh.generation && sh.stopSerial==n.stopSeen;}
    if(current) message=beginRound(n,c,job.request,job.generation);
   }
  }
  if(!haveJob && allowed && sameSession(m,n.session)) {
   const auto loopMessage=advanceLoop(n,c,now);
   if(!loopMessage.empty())message=loopMessage;
  }
  if(n.batch.active && sameSession(m,n.session)) {
   const auto batchMessage=advanceBatch(n,c,now);
   if(!batchMessage.empty())message=batchMessage;
  }
  if(!sameSession(m,n.session)) {
   invalidate(n,"操作期间场景发生变化，停止跟踪旧场景对象");
   publish(n,true,false,allowed); return;
  }
  publish(n,true,true,allowed,message);
 } catch(...) {
  publish(n,true,false,allowed,"游戏调用抛出异常；未确认操作成功，保留已有记录");
  std::lock_guard<std::mutex> lock(sh.mutex); sh.queue.cancel();
  cancelLoop(sh,"循环已停止：游戏调用异常，保留已有记录");
  n.batch={};sh.value.batchActive=false;
 }
#endif
}
}
