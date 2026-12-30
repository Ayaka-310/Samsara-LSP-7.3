#pragma once
#include "silent_route_progress.h"
#include <algorithm>
#include <array>
#include <deque>
#include <map>
#include <set>
#include <tuple>
#include <vector>

namespace OculusBatch {
inline constexpr size_t limit=20000;
struct Anchor {std::string key;uint32_t scene=3;std::array<float,3> xyz{};size_t point=0;};
struct Region {size_t center=0;std::vector<size_t> members;};
inline double distance(const std::array<float,3>& a,const std::array<float,3>& b){
 double n=0;for(unsigned i=0;i<3;i++){const double d=double(a[i])-b[i];n+=d*d;}return n;
}
inline bool valid(const Anchor& a){
 if(a.key.empty()||a.key.size()>128||!a.scene)return false;
 for(unsigned char c:a.key)if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-'))return false;
 for(float f:a.xyz)if(!std::isfinite(f)||std::fabs(f)>100000)return false;
 return true;
}
// Spatial buckets avoid an all-pairs search on the game tick. Every input
// anchor belongs to exactly one region within the requested geometric radius.
inline bool plan(const std::vector<Anchor>& anchors,float radius,std::vector<Region>& out){
 out.clear();if(anchors.size()>limit||!std::isfinite(radius)||radius<0||radius>500)return false;
 std::set<std::string> keys;
 using Cell=std::tuple<uint32_t,int,int,int>;
 std::map<Cell,std::vector<size_t>> cells;
 const double width=radius>0?radius:1.;
 for(size_t i=0;i<anchors.size();i++){
  const auto& a=anchors[i];if(!valid(a)||!keys.insert(a.key).second){out.clear();return false;}
  const int x=int(std::floor(a.xyz[0]/width)),y=int(std::floor(a.xyz[1]/width)),z=int(std::floor(a.xyz[2]/width));
  size_t best=out.size();double nearest=double(radius)*radius;
  if(radius>0)for(int dx=-1;dx<=1;dx++)for(int dy=-1;dy<=1;dy++)for(int dz=-1;dz<=1;dz++){
   const auto cell=cells.find({a.scene,x+dx,y+dy,z+dz});if(cell==cells.end())continue;
   for(size_t r:cell->second){const double d=distance(a.xyz,anchors[out[r].center].xyz);if(d<=nearest){nearest=d;best=r;}}
  }
  if(best==out.size()){out.push_back({i,{}});cells[{a.scene,x,y,z}].push_back(best);}
  out[best].members.push_back(i);
 }
 return true;
}
inline uint64_t signature(const std::vector<Anchor>& anchors,float radius,const std::string& source){
 SilentRouteProgress::Digest d;d.text("oculus-batch-v1");d.text(source);d.add(radius);
 for(const auto& a:anchors){d.text(a.key);d.add(a.scene);for(float f:a.xyz)d.add(f);}return d.value;
}
enum class Read {Missing,Ready,Invalid};
// P = never executed; R = executed but unresolved; C = verified against the
// separate positive pickup ledger. Empty/missing entities can only become R.
class Queue {
 std::string path_;uint64_t signature_=0;size_t total_=0;
 std::deque<size_t> pending_,retry_;std::set<size_t> done_;
 size_t budget_=0,attempted_=0;
 uint64_t digest()const{
  SilentRouteProgress::Digest d;d.add(signature_);d.add(total_);
  auto add=[&](char kind,const auto& items){d.add(kind);const uint64_t n=items.size();d.add(n);for(auto i:items){const uint64_t id=i;d.add(id);}};
  add('P',pending_);add('R',retry_);add('C',done_);return d.value;
 }
 bool write()const{
  if(path_.empty())return false;
  const auto tmp=path_+".tmp";FILE* f=fopen(tmp.c_str(),"w");if(!f)return false;
  bool good=fprintf(f,"oculus-batch-v1 %llu %zu %zu %zu %zu %llu\n",(unsigned long long)signature_,total_,pending_.size(),retry_.size(),done_.size(),(unsigned long long)digest())>0;
  auto rows=[&](char kind,const auto& items){for(auto id:items)good=(fprintf(f,"%c %zu\n",kind,size_t(id))>0)&&good;};
  rows('P',pending_);rows('R',retry_);rows('C',done_);good=(fflush(f)==0)&&good;
#if defined(_WIN32)
  good=(_commit(_fileno(f))==0)&&good;
#else
  good=(fsync(fileno(f))==0)&&good;
#endif
  good=(fclose(f)==0)&&good;if(!good){remove(tmp.c_str());return false;}
#if defined(_WIN32)
  // Antivirus/indexer opens can briefly deny atomic replacement on Windows
  // host tests. Android always takes the single rename below.
  bool replaced=false;
  for(unsigned attempt=0;attempt<4;attempt++){
   replaced=MoveFileExA(tmp.c_str(),path_.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
   if(replaced)break;const auto error=GetLastError();
   if(error!=ERROR_SHARING_VIOLATION&&error!=ERROR_ACCESS_DENIED&&error!=ERROR_LOCK_VIOLATION)break;
   Sleep(2u<<attempt);
  }
#else
  const bool replaced=rename(tmp.c_str(),path_.c_str())==0;
#endif
  if(!replaced)remove(tmp.c_str());return replaced;
 }
public:
 size_t pending()const{return pending_.size();}size_t retry()const{return retry_.size();}size_t done()const{return done_.size();}
 size_t attempted()const{return attempted_;}size_t remainingThisRound()const{return budget_;}
 size_t total()const{return total_;}
 size_t next()const{return !pending_.empty()?pending_.front():!retry_.empty()?retry_.front():total_;}
 bool reset(const std::string& path,uint64_t key,size_t total){
  if(total>limit)return false;Queue next;next.path_=path;next.signature_=key;next.total_=total;
  for(size_t i=0;i<total;i++)next.pending_.push_back(i);
  if(!next.write())return false;*this=std::move(next);return true;
 }
 Read open(const std::string& path,uint64_t key,size_t total){
  if(total>limit)return Read::Invalid;FILE* f=fopen(path.c_str(),"r");
  if(!f){if(errno!=ENOENT)return Read::Invalid;return reset(path,key,total)?Read::Missing:Read::Invalid;}
  Queue next;next.path_=path;next.signature_=key;next.total_=total;
  char line[256]{},version[32]{},extra=0;unsigned long long sig=0,n=0,np=0,nr=0,nc=0,sum=0;
  bool good=fgets(line,sizeof line,f)&&sscanf(line,"%31s %llu %llu %llu %llu %llu %llu %c",version,&sig,&n,&np,&nr,&nc,&sum,&extra)==7&&
   std::string(version)=="oculus-batch-v1"&&sig==key&&n==total&&np<=total&&nr<=total&&nc<=total&&np+nr+nc==total;
  std::set<size_t> seen;
  for(size_t i=0;good&&i<total;i++){
   char kind=0;unsigned long long id=0;
   good=fgets(line,sizeof line,f)&&sscanf(line," %c %llu %c",&kind,&id,&extra)==2&&id<total&&seen.insert(size_t(id)).second;
   if(!good)break;
   if(kind=='P')next.pending_.push_back(size_t(id));else if(kind=='R')next.retry_.push_back(size_t(id));else if(kind=='C')next.done_.insert(size_t(id));else good=false;
  }
  good=good&&fscanf(f," %c",&extra)==EOF&&!ferror(f)&&next.pending()==np&&next.retry()==nr&&next.done()==nc&&next.digest()==sum;
  fclose(f);if(!good)return Read::Invalid;*this=std::move(next);return Read::Ready;
 }
 template<class Verified>bool reconcile(Verified verified){
  Queue next=*this;next.pending_.clear();next.retry_.clear();next.done_.clear();
  std::vector<bool> proven(total_);for(size_t i=0;i<total_;i++){proven[i]=verified(i);if(proven[i])next.done_.insert(i);}
  for(auto i:pending_)if(!proven[i])next.pending_.push_back(i);
  for(auto i:retry_)if(!proven[i])next.retry_.push_back(i);
  for(auto i:done_)if(!proven[i])next.pending_.push_back(i);
  if(next.digest()==digest())return true;if(!next.write())return false;*this=std::move(next);return true;
 }
 void beginRound(){budget_=pending()+retry();attempted_=0;}
 bool finish(size_t id,bool verified){
  if(!budget_||id>=total_||id!=next())return false;Queue next=*this;
  if(!next.pending_.empty())next.pending_.pop_front();else next.retry_.pop_front();
  if(verified)next.done_.insert(id);else next.retry_.push_back(id);
  --next.budget_;++next.attempted_;
  if(!next.write())return false;*this=std::move(next);return true;
 }
};
}
