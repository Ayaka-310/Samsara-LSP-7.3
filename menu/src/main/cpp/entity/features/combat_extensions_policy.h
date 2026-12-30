#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>
namespace ExtensionPolicy {
inline constexpr uint32_t attackTags[]={0x61a4db47,0x595040ff,0xdd300766,0};
inline bool attackState(uint32_t tag,float length){
 return std::isfinite(length)&&length>0&&std::find(std::begin(attackTags),std::end(attackTags),tag)!=std::end(attackTags);
}
inline int repeats(bool active,bool localSource,bool otherTarget,int value){
 return active&&localSource&&otherTarget?std::clamp(value,1,60):1;
}
inline float speed(bool character,float characterFactor,bool attack,float attackFactor,bool state,float original){
 return attack&&state?attackFactor:character?characterFactor:original;
}
inline bool validSpeed(float v){return std::isfinite(v)&&v>=0&&v<=100;}
inline constexpr float minimum[]={1,0,0,.1f,.1f,1,50,0,0,1,1,1,1,1,50,0,0,0,0,0};
inline constexpr float maximum[]={60,8,1,10,10,100,5000,31,1,200,8,10,5,100,5000,1,7,1,1,1};
inline constexpr float defaults[]={2,1,0,2,2,20,500,1,0,80,1,1,1,20,500,0,0,0,0,1};
inline bool integerOption(int i){return i==0||i==1||i==2||i==6||i==7||i==8||i==10||i==14||i>=15;}
inline float clamp(int i,float value){
 if(i<0||i>=20||!std::isfinite(value))return i>=0&&i<20?defaults[i]:0;
 value=std::clamp(value,minimum[i],maximum[i]);return integerOption(i)?std::round(value):value;
}
}
