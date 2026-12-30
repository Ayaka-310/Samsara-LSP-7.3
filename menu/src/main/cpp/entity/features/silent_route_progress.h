#pragma once
#include <cstdint>
#include <cstdio>
#include <string>
#include <cmath>
#include <cerrno>
#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>
#include <io.h>
#else
#include <unistd.h>
#endif

namespace SilentRouteProgress {
struct Digest {
 uint64_t value=14695981039346656037ULL;
 void bytes(const void* data,size_t count){auto*p=static_cast<const unsigned char*>(data);for(size_t i=0;i<count;i++){value^=p[i];value*=1099511628211ULL;}}
 template<class T>void add(const T& v){bytes(&v,sizeof v);}
 void text(const std::string& s){bytes(s.data(),s.size());const unsigned char end=0;add(end);}
};
struct Checkpoint {uint64_t signature=0;size_t total=0,next=0;};
enum class Read {Missing,Ready,Invalid};
inline Read load(const std::string& path,uint64_t signature,size_t total,Checkpoint& out){
 FILE*f=fopen(path.c_str(),"r");if(!f)return errno==ENOENT?Read::Missing:Read::Invalid;
 unsigned long long key=0,count=0,next=0;char version[32]{},extra=0;
 const bool valid=fscanf(f,"%31s %llu %llu %llu",version,&key,&count,&next)==4&&
  std::string(version)=="silent-route-v1"&&key==signature&&count==total&&next<=count&&fscanf(f," %c",&extra)==EOF&&!ferror(f);
 fclose(f);if(!valid)return Read::Invalid;out={key,size_t(count),size_t(next)};return Read::Ready;
}
inline bool save(const std::string& path,const Checkpoint& value){
 if(path.empty()||value.next>value.total)return false;
 const auto temporary=path+".tmp";FILE*f=fopen(temporary.c_str(),"w");if(!f)return false;
 bool good=fprintf(f,"silent-route-v1 %llu %llu %llu\n",(unsigned long long)value.signature,(unsigned long long)value.total,(unsigned long long)value.next)>0;
 good=fflush(f)==0&&good;
#if defined(_WIN32)
 good=_commit(_fileno(f))==0&&good;
#else
 good=fsync(fileno(f))==0&&good;
#endif
 good=fclose(f)==0&&good;
 if(!good){remove(temporary.c_str());return false;}
#if defined(_WIN32)
 const bool replaced=MoveFileExA(temporary.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
#else
 const bool replaced=rename(temporary.c_str(),path.c_str())==0;
#endif
 if(!replaced)remove(temporary.c_str());return replaced;
}
inline bool within(float x,float y,float z,float cx,float cy,float cz,float radius){
 if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z)||!std::isfinite(cx)||!std::isfinite(cy)||!std::isfinite(cz)||!std::isfinite(radius)||radius<=0||radius>300)return false;
 const double dx=double(x)-cx,dy=double(y)-cy,dz=double(z)-cz;
 return dx*dx+dy*dy+dz*dz<=double(radius)*radius;
}
}
