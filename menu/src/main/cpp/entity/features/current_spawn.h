#pragma once
#include <cstdint>
#include <string>
#include <cmath>
#include <deque>
#include <vector>

namespace SpawnRuntime {
enum class Kind : int { Gadget = 0, Monster = 1 };
enum class Target : int { Self = 0, Teammate = 1 };
struct Request {
 Kind kind = Kind::Gadget;
 uint32_t configId = 0;
 float offsetX = 0, offsetY = 0, offsetZ = 3, yaw = 0;
 bool syncNetwork = false;
 Target target = Target::Self;
 uint32_t teammateEntityId = 0; // Zero targets every currently available teammate once per round.
 bool absolutePosition=false;
};
struct Teammate { uint32_t entityId = 0; float distance = 0; };
struct Snapshot {
 bool supported = false, sceneReady = false, busy = false;
 unsigned owned = 0;
 uint32_t lastEntityId = 0;
 uint32_t lastSyncEntityId = 0;
 std::string lastSyncMessage;
 bool loopActive = false;
 float loopPerSecond = 1.f;
 unsigned loopCreated = 0;
 unsigned loopRounds = 0;
 std::string loopMessage;
 bool batchActive = false;
 unsigned roundTotal = 0, roundProcessed = 0, roundSubmitted = 0;
 uint32_t targetEntityId = 0;
 std::vector<Teammate> teammates;
 std::string teammateMessage;
 std::string message;
};
bool enqueue(const Request&);
bool enqueueClear();
bool loadLayoutFile(const std::string& path,Kind kind,bool syncNetwork);
void stopLayout();
bool startLoop(const Request&,float perSecond);
bool setLoopRate(float perSecond);
void stopLoop();
Snapshot snapshot();
void tick(uintptr_t base, bool allowed);
void stop();

// Shared, host-testable request and ownership rules; these perform no game calls.
namespace Detail {
inline constexpr unsigned maxQueued = 8;
inline bool syncCandidate(Kind kind,uint32_t configId) {
 return kind==Kind::Gadget && configId!=0;
}
inline bool validRequest(const Request& r) {
 return (r.kind == Kind::Gadget || r.kind == Kind::Monster) && r.configId != 0 &&
        (r.target == Target::Self || r.target == Target::Teammate) &&
        std::isfinite(r.offsetX) && std::isfinite(r.offsetY) && std::isfinite(r.offsetZ) &&
        std::isfinite(r.yaw) && std::fabs(r.offsetX) <= 10000.f &&
        std::fabs(r.offsetY) <= 10000.f && std::fabs(r.offsetZ) <= 10000.f &&
        std::fabs(r.yaw) <= 360.f;
}
inline bool validRate(float perSecond) {
 return std::isfinite(perSecond) && perSecond>=0.2f && perSecond<=10.f;
}
// One deadline, never a backlog: a late tick consumes one opportunity and starts
// the next interval from that tick. Request/generation/run are captured together.
class Loop {
 Request request_;
 uint64_t generation_=0,run_=0;
 float rate_=1.f;
 double next_=0;
 bool active_=false;
public:
 bool start(const Request& request,float rate,uint64_t generation,double now) {
  if(active_ || !validRequest(request) || !validRate(rate) || !generation || !std::isfinite(now))
   return false;
  request_=request;rate_=rate;generation_=generation;++run_;active_=true;next_=now;return true;
 }
 bool setRate(float rate,double now) {
  if(!active_ || !validRate(rate) || !std::isfinite(now))return false;
  rate_=rate;next_=now+1.0/double(rate_);return true;
 }
 void stop() {active_=false;}
 bool due(uint64_t generation,double now) const {
  return active_ && generation==generation_ && std::isfinite(now) && now>=next_;
 }
 bool take(uint64_t generation,double now) {
  if(!due(generation,now))return false;
  next_=now+1.0/double(rate_);return true;
 }
 bool finishRound(uint64_t generation,uint64_t run,double now) {
  if(!current(generation,run) || !std::isfinite(now))return false;
  next_=now+1.0/double(rate_);return true;
 }
 bool current(uint64_t generation,uint64_t run) const {
  return active_ && generation==generation_ && run==run_;
 }
 bool active() const {return active_;}
 float rate() const {return rate_;}
 uint64_t run() const {return run_;}
 const Request& request() const {return request_;}
};
inline bool localId(uint32_t id) {
 return id != 0 && ((id >> 27) & 0xfffeu) == 0x14u && (id & 0x100000u) != 0;
}
inline bool sameIdentity(uintptr_t expected, uintptr_t actual, uint32_t expectedId,
                         uint32_t actualId, uint32_t expectedConfig, uint32_t actualConfig) {
 return expected && actual && expected == actual && localId(expectedId) &&
        expectedId == actualId && expectedConfig && expectedConfig == actualConfig;
}
struct QueuedRequest { Request request; uint64_t generation = 0; bool clear = false; };
class Queue {
 std::deque<QueuedRequest> entries;
public:
 bool push(const Request& r, uint64_t generation, unsigned reserved) {
  (void)reserved;
  if(!validRequest(r) || !generation || entries.size() >= maxQueued) return false;
  entries.push_back({r, generation, false}); return true;
 }
 void clearOwned(uint64_t generation) {
  entries.clear();
  if(generation) entries.push_back({{}, generation, true});
 }
 bool pop(uint64_t generation, QueuedRequest& out) {
  while(!entries.empty()) {
   out = entries.front(); entries.pop_front();
   if(out.generation == generation) return true;
  }
  return false;
 }
 void cancel() { entries.clear(); }
 bool clearing() const { return !entries.empty() && entries.front().clear; }
 bool empty() const { return entries.empty(); }
 unsigned size() const { return static_cast<unsigned>(entries.size()); }
};
}
}
