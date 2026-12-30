#pragma once
#include <cstdio>
#include <string>
#include <map>
#include <set>
#include <cerrno>
namespace OculusProgress {
// R is a post-request disappearance observation, never a confirmed collection.
enum class Status { RemovedUnconfirmed, Confirmed };
struct Entry { unsigned category; Status status; };
class Store {
 std::string path_; std::map<std::string,Entry> entries_;
 bool write(const std::map<std::string,Entry>& next){
  auto tmp=path_+".tmp";FILE*f=fopen(tmp.c_str(),"w");if(!f)return false;
  bool good=fprintf(f,"oculus-progress-v1\n")>0;
  for(const auto& pair:next)good&=fprintf(f,"%s %u %c\n",pair.first.c_str(),pair.second.category,pair.second.status==Status::Confirmed?'C':'R')>0;
  if(fclose(f)!=0)good=false;
  if(!good||rename(tmp.c_str(),path_.c_str())!=0){remove(tmp.c_str());return false;}
  entries_=next;return true;
 }
public:
 bool open(const std::string& path){
  path_=path;entries_.clear();FILE*f=fopen(path.c_str(),"r");if(!f)return errno==ENOENT;
  char line[256]{};if(!fgets(line,sizeof line,f)||std::string(line)!="oculus-progress-v1\n"){fclose(f);return false;}
  while(fgets(line,sizeof line,f)){char key[129]{},status=0,extra=0;unsigned category;
   if(sscanf(line,"%128s %u %c %c",key,&category,&status,&extra)!=3||(status!='C'&&status!='R')){fclose(f);entries_.clear();return false;}
   entries_[key]={category,status=='C'?Status::Confirmed:Status::RemovedUnconfirmed};
  }bool good=!ferror(f);fclose(f);return good;
 }
 bool contains(const std::string& key,bool includeUnconfirmed)const{auto it=entries_.find(key);return it!=entries_.end()&&(includeUnconfirmed||it->second.status==Status::Confirmed);}
 bool mark(const std::string& key,unsigned category,Status status){auto next=entries_;next[key]={category,status};return write(next);}
 bool clear(const std::set<unsigned>& categories,bool all){auto next=entries_;for(auto i=next.begin();i!=next.end();)if(all||categories.count(i->second.category))i=next.erase(i);else ++i;return write(next);}
 bool clearKeys(const std::set<std::string>& keys){auto next=entries_;for(const auto& key:keys)next.erase(key);return write(next);}
 size_t count(unsigned category,Status status)const{size_t n=0;for(auto&p:entries_)n+=p.second.category==category&&p.second.status==status;return n;}
};
}
