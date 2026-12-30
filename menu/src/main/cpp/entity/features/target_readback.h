#pragma once
#include <cstdint>
namespace TargetReadback {
constexpr uint64_t timeoutMs=3000;
enum class Result { Waiting, Confirmed, RemovedUnconfirmed, TimedOut };
struct Window {
 uint64_t until=0;
 void start(uint64_t time,uint64_t duration=timeoutMs){until=time+duration;}
 bool expired(uint64_t time)const{return time>=until;}
 Result poll(uint64_t time,bool confirmed,bool removed,bool sent)const{
  if(confirmed)return Result::Confirmed;
  if(removed&&sent)return Result::RemovedUnconfirmed;
  return expired(time)?Result::TimedOut:Result::Waiting;
 }
};
}
