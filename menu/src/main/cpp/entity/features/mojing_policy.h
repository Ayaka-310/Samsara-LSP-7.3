#pragma once
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <string>
namespace MojingPolicy {
inline uint32_t stamina(uint32_t old,bool&previous){
 if(old==20)return old;
 uint32_t next=old;
 if((old>=6&&old<=10)||(old>=13&&old<=17)||old==33||old==41)next=5;
 else if(old==48||old==49)next=47;
 else if(old==11&&previous)next=5;
 if(old!=11)previous=old==6;
 return next;
}
inline float damage(float requested){
 requested=std::clamp(requested,1.f,2147483647.f);
 float bonus=requested<=1000000?2.5f:requested<=2000000?5.f:requested<=3000000?7.5f:
 requested<=4000000?10.f:requested<=5000000?12.5f:requested<=6000000?15.f:
 requested<=7000000?17.5f:requested<=8000000?20.f:requested<=9000000?22.5f:requested<=10000000?27.f:0;
 return requested/.4f+bonus;
}
inline bool seelie(const std::string& n){
 if(n.find("gear_seelialamp")!=n.npos||n.find("lifeseeliebase")!=n.npos||n.find("gear_desertseelialamp")!=n.npos||n.find("_electricseelie")!=n.npos)return false;
 return n.find("gear_seelie")!=n.npos||n.find("_lifeseelie")!=n.npos||n.find("_fireseelie")!=n.npos||n.find("_litseelie")!=n.npos;
}
inline uint32_t random(uint32_t& state){if(!state)state=0x9e3779b9;state^=state<<13;state^=state>>17;state^=state<<5;return state;}
inline bool filename(const std::string& n){return !n.empty()&&n.size()<128&&n.find('/')==n.npos&&n.find('\\')==n.npos&&n!="."&&n!=".."&&n.find("..")==n.npos;}
inline int routeStep(int current,int delta,size_t total){if(!total)return -1;return std::clamp(current+delta,0,int(total)-1);}
inline float minimum[]={1,1,.1f,.1f,1,50,0,-100,-100,-100,0,0,-720,0,.1f,.1f,.1f,0,.1f,1,0,1,10,1,0,0,1};
inline float maximum[]={15,15,100,10,200,5000,31,100,100,100,7,7,720,7,10,10,10,63,10,50,7,20000000,2000,30,8,1,20000000};
inline float defaults[]={2,2,5,2,30,250,1,0,0,3,1,2,45,1,1.5f,1.5f,1.5f,1,2,2,0,100,500,8,0,0,10000};
inline bool integral(int i){return i==5||i==6||i==10||i==11||i==13||i==17||i==20||i>=21;}
inline float normalized(int i,float v){if(i<0||i>=27)return 0;if(!std::isfinite(v))return defaults[i];v=std::clamp(v,minimum[i],maximum[i]);return integral(i)?std::round(v):v;}
}
