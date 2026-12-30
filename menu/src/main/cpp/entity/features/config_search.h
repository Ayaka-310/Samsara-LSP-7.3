#pragma once
#include <fcntl.h>
#include <unistd.h>
#include <vector>
#include <unordered_set>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cerrno>
#if defined(__linux__)
#include <sys/uio.h>
#endif
#include "config_routes.h"
namespace ConfigSearch {
// Kernel-assisted self reads reject unmapped addresses without rebuilding the
// complete process map on the game thread. Preserve the compatibility fallback.
struct Memory{
 int fd=-1,process=0;bool local=false,kernel=false;std::vector<std::pair<uintptr_t,uintptr_t>> ranges;
 Memory(int pid=0){local=pid==0;if(local){
#if defined(__linux__)
  process=getpid();static const bool supported=[](){unsigned char in=0x5a,out=0;iovec destination{&out,1},source{&in,1};return process_vm_readv(getpid(),&destination,1,&source,1,0)==1&&out==in;}();kernel=supported;
#endif
  if(!kernel){FILE*f=fopen("/proc/self/maps","r");if(f){char line[1024];while(fgets(line,sizeof line,f)){unsigned long long a,b;char permissions[5];if(sscanf(line,"%llx-%llx %4s",&a,&b,permissions)==3&&permissions[0]=='r')ranges.push_back({a,b});}fclose(f);}}
 }else{char path[64];snprintf(path,sizeof path,"/proc/%d/mem",pid);fd=open(path,O_RDONLY);}}
 ~Memory(){if(fd>=0)close(fd);}
 // Android tagged heap pointers retain their tag for local MTE/TBI access.
 // /proc maps and pread offsets use the address without the top-byte tag.
 static uintptr_t address(uintptr_t p){return p&0x00ffffffffffffffULL;}
 bool read(uintptr_t p,void*out,size_t n){auto a=address(p);if(a<65536||a>=(1ULL<<48)||n>65536||a+n<a||(!out&&n))return false;if(!n)return true;if(!local)return fd>=0&&pread(fd,out,n,a)==ssize_t(n);
#if defined(__linux__)
  if(kernel){iovec destination{out,n},source{reinterpret_cast<void*>(a),n};ssize_t result;do{result=process_vm_readv(process,&destination,1,&source,1,0);}while(result<0&&errno==EINTR);return result==ssize_t(n);}
#endif
  auto it=std::upper_bound(ranges.begin(),ranges.end(),a,[](uintptr_t v,const auto&r){return v<r.first;});if(it==ranges.begin())return false;--it;if(a<it->first||a+n>it->second)return false;memcpy(out,(const void*)p,n);return true;}
 template<class T>T value(uintptr_t p){T t{};if(!read(p,&t,sizeof t))return T{};return t;}
};
static uintptr_t find(Memory&mem,uintptr_t root){
 std::vector<uintptr_t> nodes{root};std::unordered_set<uintptr_t> seen;
 for(size_t i=0;i<nodes.size()&&i<2048;i++){
  auto p=nodes[i];if(!p||!seen.insert(p).second)continue;
  auto k=mem.value<uintptr_t>(p),n=mem.value<uintptr_t>(k+0x50);char name[128]{};if(!mem.read(n,name,127))continue;
  if(!strcmp(name,"HBEHBDOMKLE")){auto str=mem.value<uintptr_t>(p+0x48);if(mem.value<int>(str+0x10)==11){char16_t chars[11];if(mem.read(str+0x14,chars,22)&&!memcmp(chars,u"CrashDamage",22))return p;}continue;}
  auto it=std::lower_bound(std::begin(routeClasses),std::end(routeClasses),name,[](const RouteClass&r,const char*s){return strcmp(r.name,s)<0;});if(it==std::end(routeClasses)||strcmp(it->name,name))continue;
  for(unsigned f=0;f<it->count&&nodes.size()<8192;f++){
   auto route=routeFields[it->start+f];auto child=mem.value<uintptr_t>(p+route.offset);if(!child)continue;
   if(route.kind==0){nodes.push_back(child);continue;}
   uintptr_t array=child;uint64_t count=0;size_t stride=8,offset=0;
   if(route.kind==1)count=mem.value<uint64_t>(array+0x18);
   if(route.kind==2){array=mem.value<uintptr_t>(child+0x10);int c=mem.value<int>(child+0x18);if(c<0)continue;count=c;}
   if(route.kind==3){array=mem.value<uintptr_t>(child+0x18);int c=mem.value<int>(child+0x20);if(c<0)continue;count=c;stride=24;offset=16;}
   if(!array||count>256||count>mem.value<uint64_t>(array+0x18))continue;
   for(uint64_t j=0;j<count&&nodes.size()<8192;j++){if(route.kind==3&&mem.value<int>(array+0x20+j*stride)<0)continue;auto v=mem.value<uintptr_t>(array+0x20+j*stride+offset);if(v)nodes.push_back(v);}
  }
 }return 0;
}
}
