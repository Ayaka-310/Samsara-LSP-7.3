#pragma once
#include <cstdint>
#include <map>
#include <algorithm>
namespace AutoSilent {
// Disabled or occupied channels never consume scan slots or enumerate entities.
class Gate {
 uint64_t scanAt=0;
 std::map<uint64_t,uint64_t> retryAt;
public:
 void reset(){scanAt=0;retryAt.clear();}
 void defer(uint64_t now){scanAt=now+500;}
 bool due(bool enabled,bool busy,uint64_t now){
  if(!enabled||busy||now<scanAt)return false;
  defer(now);return true;
 }
 bool ready(uint64_t key,uint64_t now)const{auto it=retryAt.find(key);return it==retryAt.end()||now>=it->second;}
 void attempt(uint64_t key,uint64_t now){
  for(auto it=retryAt.begin();it!=retryAt.end();)if(now>=it->second)it=retryAt.erase(it);else ++it;
  if(retryAt.size()>=2048&&!retryAt.count(key)){
   auto oldest=std::min_element(retryAt.begin(),retryAt.end(),[](const auto&a,const auto&b){return a.second<b.second;});
   retryAt.erase(oldest);
  }
  retryAt[key]=now+30000;
 }
};
}
