namespace PickupNative {
// Temporary route demand is independent of the user's manual range switch.
std::atomic<int64_t> silentUntil{0};
bool silent(){return silentUntil.load()>millis();}
std::atomic<bool> enabled{false};std::atomic<float> radius{10};
bool wanted(){return enabled.load()||silent();}
std::atomic<int> state{0};std::atomic<uint64_t> hits{0};std::atomic<float> lastOriginal{0};
std::atomic<unsigned> playerKey{UINT32_MAX},adsorbKey{UINT32_MAX};
using FloatRead=bool(*)(unsigned,int,float*,void*);
using IntRead=bool(*)(unsigned,int,int*,void*);
using UIntRead=bool(*)(unsigned,int,unsigned*,void*);
FloatRead originalFloat=nullptr;IntRead originalInt=nullptr;UIntRead originalUInt=nullptr;
int floatHook=0,intHook=0,uintHook=0;int64_t retry=0;
bool validRadius(float v){return std::isfinite(v)&&v>=1&&v<=50;}
bool selected(unsigned key,int index){return index==0&&key!=UINT32_MAX&&(key==playerKey.load()||key==adsorbKey.load());}
template<class T>void adjust(bool ok,unsigned key,int index,T*out){
 if(!ok||!out||!wanted()||!FeatureSession::allowed()||!selected(key,index))return;
 float value=silent()?30.f:radius.load();if(!validRadius(value)||!std::isfinite(float(*out))||*out<0)return;
 lastOriginal=float(*out);*out=std::max(*out,T(value));hits++;
}
bool readFloat(unsigned key,int index,float*out,void*method){bool ok=originalFloat(key,index,out,method);adjust(ok,key,index,out);return ok;}
bool readInt(unsigned key,int index,int*out,void*method){bool ok=originalInt(key,index,out,method);adjust(ok,key,index,out);return ok;}
bool readUInt(unsigned key,int index,unsigned*out,void*method){bool ok=originalUInt(key,index,out,method);adjust(ok,key,index,out);return ok;}
bool resolve(){
 auto text=((void*(*)(void*,const char*,void*))(base+(0x8ed74ac)))(nullptr,"INCDEEFPNHL, Assembly-CSharp",nullptr);
 if(!text)return false;
 auto type=((void*(*)(void*,void*))(base+(0x8e7b9e4)))(text,nullptr);if(!type)return false;
 auto names=(uintptr_t)((void*(*)(void*,void*))(base+(0x8db3d54)))(type,nullptr);
 auto values=(uintptr_t)((void*(*)(void*,void*))(base+(0x8db3d34)))(type,nullptr);
 auto count=safeValue<uint64_t>(names+0x18);if(!names||!values||!count||count>8192||count!=safeValue<uint64_t>(values+0x18))return false;
 unsigned player=UINT32_MAX,adsorb=UINT32_MAX;
 for(unsigned i=0;i<count;i++){
  auto name=managedName(safeValue<uintptr_t>(names+0x20+i*8));
  if(name!="CONST_VALUE_PLAYER_PICKUP_RANGE"&&name!="CONST_VALUE_ADSORBATE_PICKUP_RANGE")continue;
  auto value=safeValue<uint32_t>(values+0x20+i*4);if(value>UINT32_MAX)return false;
  if(name=="CONST_VALUE_PLAYER_PICKUP_RANGE")player=unsigned(value);else adsorb=unsigned(value);
 }
 if(player==UINT32_MAX||adsorb==UINT32_MAX||player==adsorb)return false;
 playerKey=player;adsorbKey=adsorb;return true;
}
void tick(){
 if(!wanted()){state=0;return;}
 if(enabled&&!validRadius(radius)){enabled=false;state=4;if(!silent())return;}
 if(playerKey==UINT32_MAX){state=1;if(millis()<retry)return;retry=millis()+2000;if(!resolve())return;}
 auto install=[](int&status,uintptr_t rva,void*replacement,void**original){if(!status)status=SafeHooks::install(SafeHooks::Pickup,(void*)(base+(rva)),replacement,original)?-1:1;};
 install(floatHook,0xc89d030,(void*)readFloat,(void**)&originalFloat);
 install(intHook,0xc897298,(void*)readInt,(void**)&originalInt);
 install(uintHook,0xc89c804,(void*)readUInt,(void**)&originalUInt);
 if(floatHook<0||intHook<0||uintHook<0){enabled=false;silentUntil=0;state=3;return;}
 state=2;
}
void configure(bool on,float value){radius=validRadius(value)?value:10;enabled=on&&validRadius(value);}
}
