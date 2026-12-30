#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace SilentPacket {
inline constexpr uint16_t unionCommand=0x5dc7, combatCommand=0x169f;
struct Slice{uint8_t* data;size_t size;};
struct Field{unsigned number,wire;uint64_t value;Slice bytes;};

inline bool varint(Slice s,size_t& offset,uint64_t& value){
 value=0;
 for(unsigned i=0;i<10&&offset<s.size;i++){
  const auto byte=s.data[offset++];
  if(i==9&&byte>1)return false;
  value|=uint64_t(byte&127)<<(i*7);
  if(!(byte&128))return true;
 }
 return false;
}
inline bool parse(Slice s,std::vector<Field>& fields){
 size_t offset=0;
 while(offset<s.size){
  uint64_t tag;
  if(!varint(s,offset,tag)||tag<8||tag>UINT32_MAX)return false;
  Field field{unsigned(tag>>3),unsigned(tag&7),0,{}};
  if(field.wire==0){
   if(!varint(s,offset,field.value))return false;
  }else{
   uint64_t size=field.wire==5?4:8;
   if(field.wire==2){if(!varint(s,offset,size))return false;}
   else if(field.wire!=5&&field.wire!=1)return false;
   if(size>s.size-offset)return false;
   field.bytes={s.data+offset,size_t(size)};
   offset+=size;
  }
  fields.push_back(field);
 }
 return true;
}
inline std::vector<Slice> children(Slice s,unsigned number){
 std::vector<Field> fields;
 std::vector<Slice> result;
 if(parse(s,fields))for(auto& f:fields)if(f.number==number&&f.wire==2)result.push_back(f.bytes);
 return result;
}
inline bool hasValue(Slice s,unsigned number,uint64_t value){
 std::vector<Field> fields;
 if(!parse(s,fields))return false;
 unsigned found=0;
 for(auto& f:fields)if(f.number==number){
  if(f.wire!=0||f.value!=value)return false;
  ++found;
 }
 return found==1;
}
inline bool coordinates(Slice s,uint8_t* (&xyz)[3]){
 std::vector<Field> fields;
 if(!parse(s,fields))return false;
 for(auto& f:fields)if(f.number<=3){
  auto& axis=xyz[f.number-1];
  if(axis||f.wire!=5)return false;
  float value;
  std::memcpy(&value,f.bytes.data,sizeof value);
  if(!std::isfinite(value)||std::fabs(value)>100000)return false;
  axis=f.bytes.data;
 }
 return xyz[0]&&xyz[1]&&xyz[2];
}
inline std::vector<uint8_t*> positions(Slice frame,uint32_t actor){
 const auto p=frame.data;
 const auto size=frame.size;
 if(!p||!actor||size<12||size>65536)return {};
 auto be16=[](const uint8_t* a){return (unsigned(a[0])<<8)|a[1];};
 auto be32=[](const uint8_t* a){return (uint32_t(a[0])<<24)|(uint32_t(a[1])<<16)|(uint32_t(a[2])<<8)|a[3];};
 if(be16(p)!=0x4567||be16(p+2)!=unionCommand||be16(p+size-2)!=0x89ab)return {};
 const auto header=be16(p+4),body=be32(p+6);
 if(uint64_t(header)+body+12!=size)return {};

 std::vector<uint8_t*> result;
 // UnionCmdNotify -> CombatInvocationsNotify -> EntityMove -> MotionInfo.pos.
 for(auto command:children({p+10+header,body},12)){
  if(!hasValue(command,2,combatCommand))continue;
  for(auto combat:children(command,14))for(auto invocation:children(combat,14)){
   if(!hasValue(invocation,6,7))continue;
   for(auto move:children(invocation,8)){
    if(!hasValue(move,1,actor))continue;
    for(auto motion:children(move,2))for(auto vector:children(motion,1)){
     uint8_t* xyz[3]{};
     if(coordinates(vector,xyz))result.insert(result.end(),xyz,xyz+3);
     if(result.size()>384)return {};
    }
   }
  }
 }
 return result;
}
}
