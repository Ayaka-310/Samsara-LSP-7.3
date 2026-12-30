#include <iomanip>
#include "game_storage_paths.h"
#include "feature_vm_core.h"
#include "chest_state.h"
#include "current_components.h"
#include "current_silent_packet.h"
#include "current_misc.h"
#include "FeatureSession.hpp"
extern "C" void esp_chest_guard_aura(int enabled,float x,float y,float z);
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>
#include <atomic>
#include <cmath>
#include <dirent.h>
#include <tuple>
#include <time.h>
#include "dobby.h"
#include "safe_hooks.h"
#include "config_search.h"
#include "anchor_debug.h"


#include <mutex>
#include <algorithm>
#include <set>
#include <map>
#include <string>
#include "oculus_pickup_request.h"
#include "target_readback.h"
#include "oculus_embedded_coordinates.h"
#include "oculus_route.h"
#include "oculus_progress.h"
#include "oculus_server_state.h"
#include "oculus_batch.h"
#include "silent_wait.h"
#include "silent_route_progress.h"
#include "auto_silent_gate.h"
#include "chest_open_request.h"
#include "native_pickup_request.h"
#include "mojing_ports.h"
#include "silent_pickup.h"
#include "oculus_route_control.h"
#include "oculus_journal.h"
#include "teleport_coordinates.h"
#include <cctype>
#include <sys/stat.h>
extern "C" int esp_game_build_supported(uintptr_t);
namespace {
constexpr uintptr_t globalsOffset=0x158095a0, serializer=0x9211230;
constexpr uintptr_t playerGetter=0xabac65c, positionGetter=0x9547ae8;
constexpr uintptr_t mapFind=0xf85e440, unlockedCheck=0xf86791c, unlockType=0x15873210;
constexpr uintptr_t allocateMessage=0xda0d424, sendMessage=0xec74384, interact=0xecaac90, gadgetData=0xce44610;
uintptr_t base;uint32_t actorId;std::atomic<int> armed{0},patched{0};
using Serialize=bool(*)(uintptr_t,uintptr_t*,void*);Serialize original;
float target[3]{};
std::mutex positionMutex;bool repeatReports=false;
std::atomic<uint64_t> deadline{0};
uint64_t now(){timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return uint64_t(t.tv_sec)*1000+t.tv_nsec/1000000;}

uintptr_t ptr(ConfigSearch::Memory&,uintptr_t);
bool cls(ConfigSearch::Memory&,uintptr_t,const char*);
bool hook(uintptr_t packet,uintptr_t*streamRef,void*method){
 bool result=original(packet,streamRef,method);
 const bool portWanted=MojingPorts::packetWanted();
 if(!result||(armed.load()!=1&&!portWanted)||!FeatureSession::allowed())return result;
 std::lock_guard<std::mutex> guard(positionMutex);if(armed.load()!=1&&!portWanted)return result;
 if(armed.load()==1&&now()>deadline){armed=0;if(!portWanted)return result;}
 ConfigSearch::Memory m;
 if(m.value<uint16_t>(packet+0x20)!=SilentPacket::unionCommand||!cls(m,ptr(m,packet+0x10),"INAKPNJOMPE"))return result;
 auto stream=ptr(m,reinterpret_cast<uintptr_t>(streamRef));
 if(!cls(m,stream,"MemoryStream"))return result;
 auto array=ptr(m,stream+0x20);int origin=m.value<int>(stream+0x34),n=m.value<int>(stream+0x38);
 if(!array||origin!=0||n<12||n>65536||n>m.value<int>(array+0x18))return result;
 auto g=ptr(m,base+globalsOffset);auto slot=m.value<uint8_t>(base+0x158168b8)?0x17cc0:0x17cc8;auto key=ptr(m,g+slot);int keyLen=m.value<int>(key+0x18);
 if(keyLen<1||keyLen>8192)return result;
 std::vector<uint8_t> plain(n),kb(keyLen);if(!m.read(array+32,plain.data(),n)||!m.read(key+32,kb.data(),keyLen))return result;
 for(int i=0;i<n;i++)plain[i]^=kb[i%keyLen];
 const bool portChanged=portWanted&&MojingPorts::patchRotation(plain.data(),plain.size());
 bool positionChanged=false;
 auto xyz=armed.load()==1?SilentPacket::positions({plain.data(),plain.size()},actorId):std::vector<uint8_t*>{};
 if(!xyz.empty()&&armed.load()==1){
  EspVmSilent patch{plain.data(),size_t(n),kb.data(),size_t(keyLen),xyz.data(),xyz.size(),target,reinterpret_cast<unsigned char*>(array+32)};
  if(esp_vm_silent_patch(&patch)){
   positionChanged=true;
   if(!repeatReports)armed=0;
   patched.fetch_add(1);

  }
 }
 if(portChanged&&!positionChanged)for(int i=0;i<n;i++)reinterpret_cast<uint8_t*>(array+32)[i]=plain[i]^kb[i%keyLen];
 return result;
}
uintptr_t ptr(ConfigSearch::Memory&m,uintptr_t a){return m.value<uintptr_t>(a);}
bool cls(ConfigSearch::Memory&m,uintptr_t a,const char*n){return CurrentComponents::classIs(m,a,n);}

constexpr uintptr_t oculusReplyParser=0xa564b94,oculusDisappearParser=0x10324dd4;
using ParseMessage=void(*)(uintptr_t,uintptr_t,void*);
ParseMessage originalOculusReply=nullptr,originalOculusDisappear=nullptr;
std::mutex receiptMutex;OculusServer::Receipt oculusReceipt;
std::atomic<uint32_t> pendingOculus{0};bool oculusObserversInstalled=false;
void clearOculusReceipt(){std::lock_guard<std::mutex> guard(receiptMutex);pendingOculus=0;oculusReceipt.clear();}
void oculusReplyHook(uintptr_t message,uintptr_t reader,void* method){
 originalOculusReply(message,reader,method);
 if(!pendingOculus.load())return;
 ConfigSearch::Memory m;
 std::lock_guard<std::mutex> guard(receiptMutex);
 OculusServer::readReply(m,message,oculusReceipt,now());
}
void oculusDisappearHook(uintptr_t message,uintptr_t reader,void* method){
 originalOculusDisappear(message,reader,method);
 if(!pendingOculus.load())return;
 ConfigSearch::Memory m;
 std::lock_guard<std::mutex> guard(receiptMutex);
 OculusServer::readDisappear(m,message,oculusReceipt,now());
}
bool ensureOculusObservers(ConfigSearch::Memory& m){
 if(oculusObserversInstalled){SafeHooks::want(SafeHooks::OculusReply,true);return true;}
 // Exact parser entry + command-return stubs, independently recovered from ELF.
 if(m.value<uint32_t>(base+oculusReplyParser)!=0xf81a0ffe||
    m.value<uint32_t>(base+0xa564b88)!=0x5289e920||
    m.value<uint32_t>(base+oculusDisappearParser)!=0xa9bb6ffe||
    m.value<uint32_t>(base+0x10325068)!=0x5280bf40)return false;
 if(SafeHooks::install(SafeHooks::OculusReply,(void*)(base+oculusReplyParser),(void*)oculusReplyHook,(void**)&originalOculusReply)||
    SafeHooks::install(SafeHooks::OculusReply,(void*)(base+oculusDisappearParser),(void*)oculusDisappearHook,(void**)&originalOculusDisappear)){
  SafeHooks::want(SafeHooks::OculusReply,false);return false;
 }
 oculusObserversInstalled=true;return true;
}
}

namespace {
enum class TargetKind { Anchor, Oculus, Chest, Pickup };
enum class Source { Live, Embedded, Imported };
constexpr int pickupScope=3,rangeScope=4,pickupStage=6;
constexpr float pickupRadius=SilentPickup::radius;
struct Point{uint32_t scene=0,id=0,config=0,state=ChestState::unknown;uintptr_t entity=0;float xyz[3]{};bool tower=false,unlocked=false;TargetKind kind=TargetKind::Anchor;Source source=Source::Live;unsigned coordinateIndex=0,heightIndex=0;};
struct RouteSettings{Source source;std::string filename=TeleportCoordinates::defaultFilename;};
RouteSettings routes[]={{Source::Embedded},{Source::Embedded},{Source::Live},{Source::Imported,""},{Source::Live},{Source::Embedded}};
std::vector<std::string> coordinateFiles;
RouteSettings& routeFor(int scope){return routes[scope>=0&&scope<=rangeScope?scope:5];}
std::mutex stateMutex;std::vector<Point> points;
std::atomic<bool> needed{false},rangeEnabled{false};
AutoSilent::Gate rangeGate;constexpr bool rangeChests=false;bool rangeOculi=true,rangePickups=false;
uintptr_t rangeWorld=0;uint32_t rangeActor=0;unsigned rangeChestAttempts=0,rangeOculusAttempts=0,rangePickupAttempts=0;
bool scanRequested=false,startRequested=false,stopRequested=false,running=false,includeTowers=false,includeAnchors=true,includeOculi=true,installed=false;constexpr bool includeChests=false;
int openedCount=0;
ChestState::GuardWindow guardWindow;bool guardEnabled=true;float guardSeconds=2.f;uint64_t runGuardWaitMs=2000;bool guardLoaded=false;
void loadGuard(){if(guardLoaded)return;guardLoaded=true;FILE*f=fopen(GameStoragePaths::esp("chest_guard_wait.cfg"),"r");if(f){float v;if(fscanf(f,"%f",&v)==1)guardSeconds=SilentWait::normalized(v);fclose(f);}}
void saveGuard(){FILE*f=fopen(GameStoragePaths::esp("chest_guard_wait.cfg"),"w");if(f){fprintf(f,"%.3f\n",guardSeconds);fclose(f);}}
void releaseGuard(){esp_chest_guard_aura(0,0,0,0);guardWindow.release();}
int scanScope=-1;
size_t cursor=0;int ok=0,failed=0,skipped=0,removed=0,reported=0,stage=0,totalConfigs=0;
uint32_t runActor=0,runScene=0;uintptr_t runAvatar=0,runWorld=0,runMap=0;
uint64_t nextAt=0,requestAt=0;bool pickupSent=false;TargetReadback::Window readback;
std::string message="请先扫描目标";
float rangeRadius=300.f;
float waitSeconds=3.f,pickupWaitSeconds=3.f;uint64_t runWaitMs=3000;bool waitLoaded=false;
std::set<uint32_t> pickupAttempts;
std::map<uint32_t,uintptr_t> pickupPending;
SilentPickup::Route pickupRoute;
int pickupUnconfirmed=0,pickupFastSkipped=0;
OculusRouteControl::Decision oculusDecision;
OculusRouteControl::Probe oculusPointProbe;
OculusJournal::Store oculusJournal;
bool oculusJournalReady=false,oculusProgressRefresh=false;
uint32_t oculusTargetUid=0,oculusTargetScene=3,oculusActiveScene=3;
bool resumeOculusRun();
void loadWait(){if(waitLoaded)return;waitLoaded=true;FILE*f=fopen(GameStoragePaths::esp("silent_wait.cfg"),"r");if(f){float value;if(fscanf(f,"%f",&value)==1)waitSeconds=SilentWait::normalized(value);fclose(f);}}
void saveWait(){FILE*f=fopen(GameStoragePaths::esp("silent_wait.cfg"),"w");if(f){fprintf(f,"%.3f\n",waitSeconds);fclose(f);}}

OculusProgress::Store progress;bool progressReady=false,progressLoaded=false,skipUnconfirmed=true;
OculusProgress::Store serverProgress;bool serverProgressReady=false,serverPriority=true;
uint32_t progressUid=0;int confirmedOculi=0;unsigned hintedPoints=0,loadedOculi=0;
std::vector<OculusServer::Hint> serverHints;std::set<unsigned> liveOculusCoordinates;
char cacheProfile[64]="default";bool categoriesSelected[EmbeddedOculi::categoryCount]{};bool categoriesInitialized=false;
void initializeCategories(){if(categoriesInitialized)return;for(unsigned i=0;i<EmbeddedOculi::categoryCount;i++)categoriesSelected[i]=strstr(EmbeddedOculi::categories[i],"神瞳")!=nullptr;categoriesInitialized=true;}
bool loadProgress(){
 progressLoaded=false;progressReady=false;
 for(const char*c=cacheProfile;*c;c++)if(!std::isalnum(static_cast<unsigned char>(*c))&&*c!='_'&&*c!='-')return false;
 if(!cacheProfile[0])return false;
 progressLoaded=true;progressReady=progress.open(std::string(GameStoragePaths::esp("oculus_progress_"))+cacheProfile+".txt");return progressReady;
}
uint32_t localOculusUid(ConfigSearch::Memory& m,uintptr_t globals){
 const auto avatar=reinterpret_cast<uintptr_t(*)(void*)>(base+playerGetter)(nullptr);
 const auto manager=ptr(m,globals+0x9200);
 if(!cls(m,avatar,"PECHLEKMHDF")||!cls(m,manager,"PIDAHDPFKBG"))return 0;
 const auto runtime=m.value<uint32_t>(avatar+0x3f4);if(!runtime)return 0;
 const auto role=reinterpret_cast<uintptr_t(*)(uintptr_t,uint32_t,void*)>(base+gadgetData)(manager,runtime,nullptr);
 if(!cls(m,role,"LOPOKBINJOP")||m.value<uint64_t>(role+0x38)!=m.value<uint64_t>(avatar+0x558))return 0;
 return m.value<uint32_t>(role+0x2b4);
}
void loadServerProgress(ConfigSearch::Memory& m,uintptr_t globals){
 serverProgressReady=false;oculusJournalReady=false;progressUid=localOculusUid(m,globals);
 for(const char* c=cacheProfile;*c;c++)if(!std::isalnum(static_cast<unsigned char>(*c))&&*c!='_'&&*c!='-')return;
 if(!progressUid||!cacheProfile[0])return;
 serverProgressReady=serverProgress.open(std::string(GameStoragePaths::esp("oculus_confirmed72_"))+cacheProfile+"_"+std::to_string(progressUid)+".txt");
 oculusJournalReady=oculusJournal.open(std::string(GameStoragePaths::esp("oculus_route_journal_"))+cacheProfile+"_"+std::to_string(progressUid)+".txt");
}
bool resumeLast=true,checkpointValid=false;int selectedStart=1;size_t savedNext=0;
bool batchActive=false;
bool oculusBatchRoute();
uint64_t routeSignature=0;std::string checkpointPath;
bool checkpointScope(){return scanScope==0||scanScope==1;}
bool persistCursor(){
 if(batchActive)return true; // The durable region queue commits only completed probes.
 if(!checkpointScope()||checkpointPath.empty())return true;
 const bool saved=SilentRouteProgress::save(checkpointPath,{routeSignature,points.size(),cursor});
 if(saved){savedNext=cursor;checkpointValid=true;}return saved;
}
void prepareCheckpoint(){
 if(oculusBatchRoute()){checkpointValid=false;checkpointPath.clear();return;}
 SilentRouteProgress::Digest digest;digest.add(scanScope);const auto&route=routeFor(scanScope);
 digest.add(route.source);digest.text(route.filename);digest.text(cacheProfile);if(scanScope==1)digest.add(progressUid);
 for(const auto&p:points){digest.add(p.kind);digest.add(p.source);digest.add(p.scene);digest.add(p.id);digest.add(p.config);digest.add(p.coordinateIndex);digest.add(p.heightIndex);for(float value:p.xyz)digest.add(value);}
 const bool same=routeSignature==digest.value;
 routeSignature=digest.value;checkpointValid=false;savedNext=0;checkpointPath.clear();
 if(!checkpointScope())return;
 for(const char*c=cacheProfile;*c;c++)if(!((*c>='a'&&*c<='z')||(*c>='A'&&*c<='Z')||(*c>='0'&&*c<='9')||*c=='_'||*c=='-')){message="缓存分组无效";return;}
 if(!cacheProfile[0]){message="缓存分组为空";return;}
 checkpointPath=std::string(GameStoragePaths::esp("silent_route_"))+cacheProfile+"_"+std::to_string(scanScope)+"_"+std::to_string(routeSignature)+".txt";
 SilentRouteProgress::Checkpoint value;
 auto state=SilentRouteProgress::load(checkpointPath,routeSignature,points.size(),value);
 if(state==SilentRouteProgress::Read::Ready){checkpointValid=true;savedNext=value.next;}
 else if(state==SilentRouteProgress::Read::Invalid){message="执行进度记录无效，可选择起点重新开始";}
 if(!same)selectedStart=1;
 if(resumeLast&&checkpointValid&&scanScope!=1)selectedStart=int(savedNext)+1;
}
bool cachedPoint(const Point& point){
 if(point.source!=Source::Embedded||point.kind==TargetKind::Anchor||point.kind==TargetKind::Pickup)return false;
 if(point.kind==TargetKind::Oculus)return serverProgressReady&&!liveOculusCoordinates.count(point.coordinateIndex)&&
  !OculusServer::preferred(serverHints,point.scene,point.xyz)&&serverProgress.contains(EmbeddedOculi::points[point.coordinateIndex].id,false);
 return progressReady&&progress.contains(EmbeddedOculi::points[point.coordinateIndex].id,skipUnconfirmed);
}
struct V{float x,y,z;};
using Interact=void(*)(void*,unsigned,unsigned,int,int,unsigned,bool,bool,bool,unsigned,bool,bool,void*);
using UnlockCheck=bool(*)(uintptr_t,uint32_t,uint32_t,void*);
const char* kindName(TargetKind kind){return kind==TargetKind::Anchor?"anchor":kind==TargetKind::Oculus?"oculus":kind==TargetKind::Chest?"chest":"pickup";}


void disarm(){std::lock_guard<std::mutex> guard(positionMutex);armed=0;repeatReports=false;esp_silent_pickup_range(false);}
void stop(const char*why,bool keepRange=false){oculusDecision.clear();clearOculusReceipt();SafeHooks::want(SafeHooks::OculusReply,false);const bool hadWork=running||needed.load()||scanRequested||startRequested;const bool saved=!running||persistCursor();if(hadWork){}if(!keepRange)rangeEnabled=false;releaseGuard();guardWindow.reset();disarm();running=false;batchActive=false;scanRequested=startRequested=false;stage=0;message=saved?why:"执行进度保存失败，已停止";needed=false;if(keepRange)rangeGate.defer(now());}
template<class F>F call(uintptr_t rva){return reinterpret_cast<F>(base+rva);}
void requestChest(uintptr_t sender,const Point& point,bool start){
 ChestOpenRequest::invoke(call<Interact>(interact),(void*)sender,point.id,point.config,start);
 {}
}
bool requestOculus(uintptr_t sender,const Point& point){
 OculusPickupRequest::Params params;
 if(!OculusPickupRequest::verifiedTemplate(point.config,params))return false;
 if(oculusObserversInstalled){std::lock_guard<std::mutex> guard(receiptMutex);oculusReceipt.begin(point.id,point.config,readback.until);pendingOculus=point.id;}
 OculusPickupRequest::invoke(call<Interact>(interact),(void*)sender,point.id,params);
 {}
 return true;
}
std::vector<std::pair<uint32_t,uintptr_t>> dictionary(ConfigSearch::Memory&m,uintptr_t d){
 std::vector<std::pair<uint32_t,uintptr_t>> out;if(!cls(m,d,"Dictionary`2"))return out;
 // Reference-valued entries have a 24-byte stride. Empty entries have null values.
 auto a=ptr(m,d+0x28);auto n=m.value<uint64_t>(a+0x18);if(!a||n>30000)return out;
 for(uint64_t i=0;i<n;i++){auto e=a+0x20+i*24;if(m.value<int>(e)<0)continue;auto v=ptr(m,e+16);auto key=m.value<uint32_t>(e+8);if(key&&v)out.push_back({key,v});}
 if(a!=ptr(m,d+0x28))out.clear();
 return out;
}
uint32_t sceneId(ConfigSearch::Memory&m,uintptr_t root){auto scene=ptr(m,root+0x8c40);return cls(m,scene,"HBIJFOJIFAH")?m.value<uint32_t>(scene+0x208):0;}
void refreshCoordinateFiles(){
 coordinateFiles.clear();
 mkdir(TeleportCoordinates::directory,0770);
 DIR* directory=opendir(TeleportCoordinates::directory);
 if(!directory)return;
 while(coordinateFiles.size()<512){
  auto* entry=readdir(directory);if(!entry)break;
  if(entry->d_type!=DT_REG&&entry->d_type!=DT_UNKNOWN)continue;
  std::string filename=entry->d_name;
  const auto dot=filename.find_last_of('.');
  if(dot==std::string::npos||dot==0)continue;
  auto extension=filename.substr(dot);
  for(char& c:extension)c=char(std::tolower(static_cast<unsigned char>(c)));
  if(extension==".txt"||extension==".csv")coordinateFiles.push_back(std::move(filename));
 }
 closedir(directory);
 std::sort(coordinateFiles.begin(),coordinateFiles.end());
}
bool loadImported(const RouteSettings& route,std::vector<TeleportCoordinates::Position>& coordinates,bool tagged){
 if(route.filename.empty()){stop("请选择坐标文件");return false;}
 const auto path=std::string(TeleportCoordinates::directory)+"/"+route.filename;
 const auto append=tagged?TeleportCoordinates::appendTagged:TeleportCoordinates::appendPlain;
 const auto result=TeleportCoordinates::loadFile(path.c_str(),coordinates,append);
 using TeleportCoordinates::LoadError;
 if(result.error==LoadError::None){
  for(size_t i=0;i<coordinates.size();++i){
   const auto& point=coordinates[i];
   if(std::fabs(point.x)>=100000.f||std::fabs(point.y)>=100000.f||std::fabs(point.z)>=100000.f){
    stop(("第 "+std::to_string(i+1)+" 个坐标超出静默范围").c_str());return false;
   }
  }
  return true;
 }
 if(result.error==LoadError::TooLarge)stop("坐标文件超出限制，最多 4096 个点");
 else if(result.error==LoadError::InvalidLine)stop(("第 "+std::to_string(result.line)+" 行坐标无效"+(tagged?"":"，请使用 X,Y,Z")).c_str());
 else stop("坐标文件为空或无法读取");
 return false;
}
std::vector<Point> snapshotAnchors(ConfigSearch::Memory&m,uintptr_t map,UnlockCheck check){
 std::vector<Point> result;
 for(auto scene:dictionary(m,ptr(m,map+0x90)))if(scene.first==3)for(auto item:dictionary(m,scene.second)){
  ++totalConfigs;if(!cls(m,item.second,"OCBCKGDCGME"))continue;
  int kind=m.value<int>(item.second+0x54);if(kind!=0&&kind!=1)continue;
  auto config=call<uintptr_t(*)(uintptr_t,uint32_t,uint32_t,void*)>(mapFind)(map,scene.first,item.first,nullptr);
  if(!config||!CurrentComponents::same(config,item.second))continue;
  Point point;point.scene=scene.first;point.id=item.first;point.entity=config;point.tower=kind==1;
  bool valid=point.id!=0;
  for(int i=0;i<3;i++){point.xyz[i]=m.value<float>(config+0x18+i*4);valid&=std::isfinite(point.xyz[i])&&std::fabs(point.xyz[i])<100000;}
  if(!valid)continue;
  point.unlocked=check(map,point.scene,point.id,nullptr);result.push_back(point);
 }
 return result;
}
void addImported(const std::vector<TeleportCoordinates::Position>& coordinates,TargetKind kind,const std::vector<Point>& anchors,uint32_t scene=3){
 std::set<std::tuple<float,float,float>> visitedCoordinates;
 std::set<uint32_t> visitedAnchors;
 for(const auto& position:coordinates){
  if(!visitedCoordinates.emplace(position.x,position.y,position.z).second)continue;
  Point point;point.scene=scene;point.kind=kind;point.source=Source::Imported;
  point.xyz[0]=position.x;point.xyz[1]=position.y;point.xyz[2]=position.z;
  if(kind==TargetKind::Anchor){
   const auto index=OculusRoute::nearest3d(anchors,position.x,position.y,position.z,8.f);
   if(index==anchors.size())continue;
   point=anchors[index];
   if(point.unlocked||(point.tower&&!includeTowers)||!visitedAnchors.insert(point.id).second)continue;
   point.source=Source::Imported;
  }
  points.push_back(point);
 }
}
bool snapshotCollectibles(ConfigSearch::Memory&m,uintptr_t world,std::vector<Point>&out,bool chest,const V* nearby=nullptr,bool pickup=false){
 auto list=ptr(m,world+0x180),array=ptr(m,list+0x10);int n=m.value<int>(list+0x18);if(!list||!array||n<0||n>8192||uint64_t(n)>m.value<uint64_t>(array+0x18))return false;
 auto root=ptr(m,base+globalsOffset),dataManager=ptr(m,root+0x9200);
 const auto currentScene=sceneId(m,root);if(!currentScene)return false;
 if(chest&&!cls(m,dataManager,"PIDAHDPFKBG"))return false;
 for(int i=0;i<n;i++){auto e=ptr(m,array+0x20+i*8);if(!cls(m,e,"IEICPOPOLNE"))continue;auto config=m.value<uint32_t>(e+0x448);
  auto runtime=m.value<uint32_t>(e+0x3f4);if(!runtime)continue;
  if(pickup?(!NativePickupRequest::candidate(m.value<uint32_t>(e+0x404),runtime,config)||OculusPickupRequest::knownConfig(config)):(chest?(m.value<uint32_t>(e+0x404)!=26||!config):!OculusPickupRequest::knownConfig(config)))continue;
  auto pos=call<V(*)(uintptr_t,void*)>(positionGetter)(e,nullptr);Point p;p.kind=pickup?TargetKind::Pickup:chest?TargetKind::Chest:TargetKind::Oculus;p.scene=currentScene;p.id=runtime;p.config=config;p.entity=e;p.xyz[0]=pos.x;p.xyz[1]=pos.y;p.xyz[2]=pos.z;
  if(nearby){
   const float dx=pos.x-nearby->x,dy=pos.y-nearby->y,dz=pos.z-nearby->z;
   if(!(dx*dx+dy*dy+dz*dz<=battleCollectRadius*battleCollectRadius))continue;
  }
  if(chest){
   auto data=call<uintptr_t(*)(uintptr_t,uint32_t,void*)>(gadgetData)(dataManager,runtime,nullptr);
   if(cls(m,data,"NNBNAFCINPK"))p.state=m.value<unsigned>(data+0xf8);
  }
  bool valid=true;for(float v:p.xyz)valid&=std::isfinite(v)&&std::fabs(v)<100000.f;if(valid)out.push_back(p);
 }
 return ptr(m,world+0x180)==list&&ptr(m,list+0x10)==array&&m.value<int>(list+0x18)==n;
}
bool cacheableOculus(const Point& point){
 if(point.kind!=TargetKind::Oculus||point.source!=Source::Embedded||point.coordinateIndex>=EmbeddedOculi::count)return false;
 // Hash IDs in the coordinate table are not server config IDs. Persist a
 // correlation only when no other collectible coordinate can match this entity.
 struct Coordinates{size_t size()const{return EmbeddedOculi::count;}const auto& operator[](unsigned i)const{return EmbeddedOculi::points[i];}};
 return OculusServer::uniqueCoordinate(Coordinates{},point.coordinateIndex,point.xyz,[](unsigned category){return EmbeddedOculi::categoryIsChest[category];});
}
void prioritizeOculi(ConfigSearch::Memory& m,uintptr_t globals,uintptr_t world){
 serverHints.clear();liveOculusCoordinates.clear();hintedPoints=loadedOculi=0;
 if(serverPriority)serverHints=OculusServer::snapshot(m,globals);
 std::vector<Point> live;
 if(!snapshotCollectibles(m,world,live,false))live.clear();
 std::set<unsigned> hinted;
 for(auto& p:points){
  if(p.kind!=TargetKind::Oculus||p.source!=Source::Embedded)continue;
  if(OculusServer::preferred(serverHints,p.scene,p.xyz))hinted.insert(p.coordinateIndex);
  const auto at=OculusRoute::nearest3d(live,p.xyz[0],p.xyz[1],p.xyz[2],1.f);
  if(at==live.size())continue;
  const auto& actual=live[at];Point correlated=p;
  std::copy(std::begin(actual.xyz),std::end(actual.xyz),correlated.xyz);
  if(!cacheableOculus(correlated))continue;
  p.id=actual.id;p.entity=actual.entity;p.config=actual.config;
  std::copy(std::begin(actual.xyz),std::end(actual.xyz),p.xyz);
  liveOculusCoordinates.insert(p.coordinateIndex);
 }
 hintedPoints=hinted.size();loadedOculi=liveOculusCoordinates.size();
 if(routeFor(scanScope).source!=Source::Embedded)return; // Preserve imported file order.
 std::stable_sort(points.begin(),points.end(),[&](const Point& a,const Point& b){
  auto rank=[&](const Point& p){return p.kind!=TargetKind::Oculus?3:p.id?0:OculusServer::preferred(serverHints,p.scene,p.xyz)?1:2;};
  return rank(a)<rank(b);
 });
}
uint64_t rangeKey(const Point&p){
 SilentRouteProgress::Digest key;key.add(p.kind);key.add(p.id);key.add(p.config);key.add(p.entity);key.add(rangeWorld);return key.value;
}
bool prepareAutoRange(ConfigSearch::Memory&m,uintptr_t root,uintptr_t world,uint64_t time){
 auto avatar=call<uintptr_t(*)(void*)>(playerGetter)(nullptr);
 if(sceneId(m,root)!=3||!cls(m,avatar,"PECHLEKMHDF")){message="等待当前角色和场景就绪";return false;}
 auto actor=m.value<uint32_t>(avatar+0x3f4);if(!actor){message="等待当前角色就绪";return false;}
 if(rangeWorld!=world){rangeWorld=world;rangeGate.reset();rangeGate.defer(time);}
 rangeActor=actor;
 const auto center=call<V(*)(uintptr_t,void*)>(positionGetter)(avatar,nullptr);
 std::vector<Point> candidates;
 if((rangeOculi&&!snapshotCollectibles(m,world,candidates,false))||(rangeChests&&!snapshotCollectibles(m,world,candidates,true))||(rangePickups&&!snapshotCollectibles(m,world,candidates,false,nullptr,true))){message="等待实体列表稳定";return false;}
 bool found=false;Point selected;double closest=0;
 for(const auto&p:candidates){
  if(p.kind==TargetKind::Chest&&(p.state==ChestState::unknown||ChestState::isLocked(p.state)||ChestState::isOpened(p.state)))continue;
  if(!SilentRouteProgress::within(p.xyz[0],p.xyz[1],p.xyz[2],center.x,center.y,center.z,rangeRadius)||!rangeGate.ready(rangeKey(p),time))continue;
  const double dx=double(p.xyz[0])-center.x,dy=double(p.xyz[1])-center.y,dz=double(p.xyz[2])-center.z,distance=dx*dx+dy*dy+dz*dz;
  if(!found||distance<closest){found=true;selected=p;closest=distance;}
 }
 if(!found){message="自动静默已开启，等待范围内目标";return false;}
 rangeGate.attempt(rangeKey(selected),time);
 if(selected.kind==TargetKind::Chest)++rangeChestAttempts;else if(selected.kind==TargetKind::Pickup)++rangePickupAttempts;else ++rangeOculusAttempts;
 points.assign(1,selected);cursor=0;scanScope=rangeScope;routes[rangeScope].source=Source::Live;
 checkpointPath.clear();checkpointValid=false;startRequested=true;needed=true;return true;
}
bool install(ConfigSearch::Memory&m){if(installed)return true;if(m.value<uint32_t>(base+serializer)!=0xd101c3ff)return false;if(DobbyHook((void*)(base+serializer),(void*)hook,(void**)&original)!=0)return false;installed=true;return true;}
bool supported(ConfigSearch::Memory&m){
 static uintptr_t checked=0;
 if(checked==base&&checked)return true;
 if(!esp_game_build_supported(base))return false;
 const std::pair<uintptr_t,uint32_t> entries[]={
  {playerGetter,0xa9bf4ffe},{positionGetter,0xd10103ff},{mapFind,0xd100c3ff},
  {unlockedCheck,0xf81e0ffe},{allocateMessage,0xd10103ff},{sendMessage,0xf81d0ffe},
  {interact,0xd10283ff},{gadgetData,0xd101c3ff}
 };
 for(auto [rva,word]:entries)if(m.value<uint32_t>(base+rva)!=word)return false;
 checked=base;return true;
}
using CollectKey=std::tuple<uint32_t,uint32_t,uintptr_t>;
CollectKey collectKey(const Point& p){return {p.id,p.config,p.entity};}
struct BattleCollect {
 std::map<CollectKey,uint64_t> retryAt;
 uint64_t nextScan=0;
 unsigned requests=0;
};
std::atomic<unsigned> battleMask{0};
std::atomic<unsigned> battlePickupRequests{0};
BattleCollect battleCollect;
Point battleChest;
uintptr_t battleWorld=0,battleAvatar=0;
uint32_t battleActor=0;
void resetBattleTargets(){
 battleChest={};
 battleCollect.retryAt.clear();battleCollect.nextScan=0;
}
bool canOpen(const Point& point){
 return point.state!=ChestState::unknown&&!ChestState::isLocked(point.state)&&!ChestState::isOpened(point.state);
}
constexpr uintptr_t pickupViewUpdate=0xbb0dc54, pickupOptionAt=0xe344034;
constexpr uintptr_t buttonPress=0x105f243c, uiIsActive=0xcc4a464;
constexpr uintptr_t entityById=0x7e7e854;
using ViewUpdate=void(*)(uintptr_t,void*);
ViewUpdate originalPickupView=nullptr;
std::atomic<int> pickupHookState{0};
void pickupViewHook(uintptr_t model,void* method){
 originalPickupView(model,method);
 const bool silent=needed.load();
 if(silent)return; // Coordinate pickup is driven by live entities, never UI rows.
 if(rangeEnabled.load()&&!silent)return;
 if((!silent&&(!(battleMask.load()&1)||armed.load()))||!FeatureSession::allowed())return;
 static thread_local uint64_t next=0;
 static thread_local unsigned row=0;
 const auto time=now();
 if(time<next)return;
 std::unique_lock<std::mutex> lock(stateMutex,std::defer_lock);
 if(silent&&(!lock.try_lock()||!running||stopRequested||stage!=pickupStage||
             cursor>=points.size()||!armed.load()||!patched.load()||readback.expired(time)))return;
 next=time+150;
 ConfigSearch::Memory m;
 if(!cls(m,model,"MIGICIEKMCJ"))return;
 const auto panel=ptr(m,model+0x78);
 if(!cls(m,panel,"MonoInteePanel")||!ptr(m,panel+0x10))return;
 const auto pickupPanel=ptr(m,panel+0x28);
 if(!cls(m,pickupPanel,"MonoReusableList"))return;
 const auto list=ptr(m,pickupPanel+0x40),items=ptr(m,list+0x10);
 const auto count=m.value<unsigned>(list+0x18);
 if(!items||count==0||count>128||count>m.value<uint64_t>(items+0x18)){row=0;return;}
 uintptr_t ids=0;
 if(silent){
  const auto root=ptr(m,base+globalsOffset);
  const auto world=ptr(m,root+0x9070);
  const auto avatar=call<uintptr_t(*)(void*)>(playerGetter)(nullptr);
  if(!CurrentComponents::same(world,runWorld)||sceneId(m,root)!=runScene||
     !CurrentComponents::same(avatar,runAvatar)||m.value<uint32_t>(avatar+0x3f4)!=runActor)return;
  // Pickup rows and their runtime IDs are appended and removed at the same index.
  const auto runtimeIds=ptr(m,model+0x48);
  ids=ptr(m,runtimeIds+0x10);
  if(!ids||m.value<unsigned>(runtimeIds+0x18)!=count||count>m.value<uint64_t>(ids+0x18))return;
 }
 // The game populates this list with pickup actions, separate from dialogue.
 for(unsigned i=0;i<count;i++){
  const auto index=row%count;
  row=index+1;
  uint32_t runtime=0;
  if(silent){
   runtime=m.value<uint32_t>(ids+0x20+index*4);
   if(!runtime||pickupAttempts.count(runtime))continue;
   const auto entity=call<uintptr_t(*)(uintptr_t,uint32_t,void*)>(entityById)(runWorld,runtime,nullptr);
   if(!entity||m.value<uint32_t>(entity+0x3f4)!=runtime)continue;
   const auto position=call<V(*)(uintptr_t,void*)>(positionGetter)(entity,nullptr);
   const auto& p=points[cursor];
   const float dx=position.x-p.xyz[0],dy=position.y-p.xyz[1],dz=position.z-p.xyz[2];
   if(!(dx*dx+dy*dy+dz*dz<=pickupRadius*pickupRadius))continue;
  }
  const auto item=call<uintptr_t(*)(uintptr_t,int,void*)>(pickupOptionAt)(panel,int(index),nullptr);
  if(!cls(m,item,"MonoPickupListItem")||!ptr(m,item+0x10))continue;
  const auto button=ptr(m,item+0x30);
  if(!cls(m,button,"Button")||!ptr(m,button+0x10)||!ptr(m,button+0xd8)||
     !m.value<uint8_t>(button+0xc0)||!m.value<uint8_t>(button+0xb0)||
     !call<bool(*)(uintptr_t,void*)>(uiIsActive)(button,nullptr))continue;
  if(silent){
   if(!armed.load()||readback.expired(now()))return;
   pickupAttempts.insert(runtime);
  }else if(!(battleMask.load()&1)||needed.load()||armed.load())return;
  call<void(*)(uintptr_t,void*)>(buttonPress)(button,nullptr);
  if(silent){++reported;message="已调用原生拾取";}
  else {++battlePickupRequests;}
  return;
 }
}
bool ensurePickupHook(uintptr_t module){
 if(pickupHookState.load()!=0)return pickupHookState.load()>0;
 ConfigSearch::Memory m;
 if(base!=module||!esp_game_build_supported(base)||
    m.value<uint32_t>(base+pickupViewUpdate)!=0xd100c3ff||
    m.value<uint32_t>(base+pickupOptionAt)!=0xf81f0ffe||
    m.value<uint32_t>(base+buttonPress)!=0xa9bf4ffe||
    m.value<uint32_t>(base+uiIsActive)!=0x14bacde6||
    SafeHooks::install(SafeHooks::BattlePickup,(void*)(base+pickupViewUpdate),(void*)pickupViewHook,(void**)&originalPickupView)!=0){
  pickupHookState=-1;
  battleMask.fetch_and(~1u);
  return false;
 }
 pickupHookState=1;return true;
}
void tickBattleChest(uintptr_t module){
 if(!(battleMask.load()&2))return;
 const auto time=now();
 auto& mode=battleCollect;
 if(time<mode.nextScan)return;
 ConfigSearch::Memory m;
 if(base!=module||!supported(m)||!FeatureSession::allowed())return;
 const auto g=ptr(m,base+globalsOffset),world=ptr(m,g+0x9070),sender=ptr(m,g+0x8e80);
 if(!cls(m,world,"LFEMMJADHPE")||!cls(m,sender,"DHABIHPMOAH")){resetBattleTargets();return;}
 const auto avatar=call<uintptr_t(*)(void*)>(playerGetter)(nullptr);
 const auto actor=cls(m,avatar,"PECHLEKMHDF")?m.value<uint32_t>(avatar+0x3f4):0;
 if(!actor){resetBattleTargets();return;}
 if(!CurrentComponents::same(world,battleWorld)||!CurrentComponents::same(avatar,battleAvatar)||actor!=battleActor){
  resetBattleTargets();battleWorld=world;battleAvatar=avatar;battleActor=actor;
 }
 const auto origin=call<V(*)(uintptr_t,void*)>(positionGetter)(avatar,nullptr);
 mode.nextScan=time+350;
 std::vector<Point> targets;
 if(!snapshotCollectibles(m,world,targets,true,&origin)){battleChest={};return;}
 if(battleChest.id){
  for(const auto& p:targets)if(collectKey(p)==collectKey(battleChest)&&canOpen(p)){
   requestChest(sender,p,false);++mode.requests;break;
  }
  battleChest={};return;
 }
 for(auto it=mode.retryAt.begin();it!=mode.retryAt.end();){
  if(time>=it->second)it=mode.retryAt.erase(it);else ++it;
 }
 const Point* nearest=nullptr;float best=INFINITY;
 for(const auto& p:targets){
  if(!canOpen(p)||mode.retryAt.count(collectKey(p)))continue;
  const float dx=p.xyz[0]-origin.x,dy=p.xyz[1]-origin.y,dz=p.xyz[2]-origin.z;
  const float distance=dx*dx+dy*dy+dz*dz;
  if(distance<best){best=distance;nearest=&p;}
 }
 if(!nearest)return;
 mode.retryAt.emplace(collectKey(*nearest),time+3000);
 requestChest(sender,*nearest,true);battleChest=*nearest;
 mode.nextScan=now()+ChestOpenRequest::finishDelayMs;
}
void advance(uint64_t time,const char*why){oculusDecision.clear();clearOculusReceipt();const bool pickup=cursor<points.size()&&points[cursor].kind==TargetKind::Pickup;releaseGuard();guardWindow.reset();disarm();++cursor;while(cursor<points.size()&&cachedPoint(points[cursor])){++cursor;++skipped;}stage=0;pickupSent=false;requestAt=0;nextAt=time+(pickup?SilentPickup::intervalMs:500);message=why;if(!persistCursor())stop("执行进度保存失败，已停止");}
void pauseOculusTarget(const Point& point, bool batch, const char* reason) {
    clearOculusReceipt();
    disarm();
    oculusDecision.pause(batch, point.xyz, reason);
    message = reason;
    nextAt = 0;
}
void tickPickup(ConfigSearch::Memory& m,uintptr_t globals,uintptr_t world,Point& point,uint64_t time){
 const bool coordinateRoute=scanScope==pickupScope;
 if(stage==0&&scanScope==rangeScope){
  const auto entity=call<uintptr_t(*)(uintptr_t,uint32_t,void*)>(entityById)(world,point.id,nullptr);
  if(!cls(m,entity,"IEICPOPOLNE")||!NativePickupRequest::matches(
      m.value<uint32_t>(entity+0x3f4),m.value<uint32_t>(entity+0x448),entity,
      point.id,point.config,point.entity)){
   ++skipped;
   advance(time,"目标已失效，等待重新识别");
   return;
  }
  const auto position=call<V(*)(uintptr_t,void*)>(positionGetter)(entity,nullptr);
  const auto avatarPosition=call<V(*)(uintptr_t,void*)>(positionGetter)(runAvatar,nullptr);
  if(!NativePickupRequest::within(position.x,position.y,position.z,
      avatarPosition.x,avatarPosition.y,avatarPosition.z,rangeRadius)){
   ++skipped;
   advance(time,"目标已移出范围，等待重新识别");
   return;
  }
  point.xyz[0]=position.x;point.xyz[1]=position.y;point.xyz[2]=position.z;
 }
 std::vector<Point> snapshot;
 if(!snapshotCollectibles(m,world,snapshot,false,nullptr,true)){
  stop("实体列表变化，请重新扫描",rangeEnabled.load()&&scanScope==rangeScope);
  return;
 }
 pickupRoute.refresh(time,[&](const SilentPickup::Entity& item){
  const auto entity=call<uintptr_t(*)(uintptr_t,uint32_t,void*)>(entityById)(world,item.id,nullptr);
  return cls(m,entity,"IEICPOPOLNE")&&NativePickupRequest::matches(
      m.value<uint32_t>(entity+0x3f4),m.value<uint32_t>(entity+0x448),entity,
      item.id,item.config,item.address);
 });
 removed=int(pickupRoute.disappearedCount);
 std::vector<SilentPickup::Entity> live;
 for(const auto& item:snapshot){
  if(!coordinateRoute&&!NativePickupRequest::matches(
      item.id,item.config,item.entity,point.id,point.config,point.entity))continue;
  live.push_back({item.id,item.config,item.entity,item.xyz[0],item.xyz[1],item.xyz[2]});
 }
 if(stage==0&&coordinateRoute&&pickupRoute.canSkip(time,point.xyz,live)){
  ++skipped;++pickupFastSkipped;
  advance(time,"附近已观察目标已消失且30米内无可拾取实体，快速跳过");
  return;
 }
 if(coordinateRoute){
  const int rangeState=esp_silent_pickup_range(true);
  if(rangeState<0){stop("30米拾取范围接入失败，已停止");return;}
  if(rangeState==0){
   if(!requestAt)requestAt=time;
   if(time-requestAt>=runWaitMs){++failed;advance(time,"拾取范围尚未就绪，跳过");return;}
   nextAt=time+SilentPickup::intervalMs;
   message="正在读取玩家与吸附拾取范围";
   return;
  }
 }
 if(stage==0){
  pickupRoute.begin(time,runWaitMs,point.xyz,coordinateRoute?pickupRadius:4.f);
  readback.start(time,runWaitMs);
  {
   std::lock_guard<std::mutex> guard(positionMutex);
   actorId=runActor;
   std::copy(point.xyz,point.xyz+3,target);
   patched=0;deadline=time+1000;repeatReports=true;armed=1;
  }
  stage=pickupStage;
  message="等待位置上报，准备拾取目标周围实体";
 }
 if(!armed.load()){
  ++failed;
  advance(time,"位置上报已中断，跳过");
  return;
 }
 {
  std::lock_guard<std::mutex> guard(positionMutex);
  deadline=time+1000;
 }
 if(patched.load()>0)pickupRoute.packet(time);
 const auto result=pickupRoute.poll(time,live);
 using SilentPickup::Result;
 if(result!=Result::Waiting){
  if(result==Result::PacketTimeout){++failed;advance(time,"未匹配到角色位置包，跳过");}
  else if(result==Result::Empty){++skipped;advance(time,"等待加载结束，范围内无可拾取实体");}
  else if(result==Result::Cleared){advance(time,"范围内已观察实体已清空，进入下一坐标（未确认到账）");}
  else{++pickupUnconfirmed;advance(time,"仍有未确认实体，已达重试或驻留上限，进入下一坐标");}
  return;
 }
 SilentPickup::Entity selected;
 if(pickupRoute.next(selected)){
  if(pickupRoute.attempts.size()>=16384&&
     !pickupRoute.attempts.count(SilentPickup::key(selected))){
   stop("本轮拾取实体记录已达上限，请重新开始路线");return;
  }
  const auto entity=call<uintptr_t(*)(uintptr_t,uint32_t,void*)>(entityById)(world,selected.id,nullptr);
  const auto sender=ptr(m,globals+0x8e80);
  if(!cls(m,sender,"DHABIHPMOAH")){stop("拾取请求入口不可用");return;}
  if(cls(m,entity,"IEICPOPOLNE")&&NativePickupRequest::matches(
      m.value<uint32_t>(entity+0x3f4),m.value<uint32_t>(entity+0x448),entity,
      selected.id,selected.config,selected.address)&&
     NativePickupRequest::candidate(m.value<uint32_t>(entity+0x404),selected.id,selected.config)){
   const auto position=call<V(*)(uintptr_t,void*)>(positionGetter)(entity,nullptr);
   if(NativePickupRequest::within(position.x,position.y,position.z,
       point.xyz[0],point.xyz[1],point.xyz[2],coordinateRoute?pickupRadius:4.f)&&armed.load()){
    pickupRoute.sent(selected,time);
    NativePickupRequest::invoke(call<Interact>(interact),(void*)sender,selected.id,selected.config);
    ++reported;
    message="正在拾取范围内实体，等待消失回读";
   }
  }
 }
 nextAt=time+SilentPickup::intervalMs;
}
#include "oculus_batch_runtime.h"
bool resumeOculusRun(){
 if(running||scanScope!=1||points.empty()||!oculusJournalReady||!oculusBatch.ready)return false;
 startRequested=true;needed=true;rangeEnabled=false;message="继续已保存的神瞳路线";return true;
}
bool handleOculusDecision(uint64_t time) {
    if (!oculusDecision.waiting && oculusDecision.requested == OculusRouteControl::Action::None)
        return false;
    const auto action = oculusDecision.take();
    if (action == OculusRouteControl::Action::None) {
        nextAt = time + 50;
        return true;
    }
    const bool batch = oculusDecision.batch;
    float xyz[3];
    std::copy(oculusDecision.position, oculusDecision.position + 3, xyz);
    oculusDecision.clear();
    if (action == OculusRouteControl::Action::Resume) {
        resumeOculusRun();
        return true;
    }
    if (action == OculusRouteControl::Action::Teleport) {
        oculusDecision.fresh = false;
        stop("已结束静默遍历，转交目标位置传送");
        esp_phone_teleport_to(xyz[0], xyz[1], xyz[2]);
    } else if (batch) {
        if (!batchMark(oculusBatch.anchor, OculusJournal::Status::Skipped))
            return true;
        if (oculusJournalReady &&
            !oculusJournal.mark("m_" + batchJournalGroup(oculusBatch.anchor),
                                OculusJournal::coordinate(oculusBatch.targetPoint.scene, xyz),
                                OculusJournal::Status::Skipped)) {
            stop("手动跳过位置保存失败，已停止");
            return true;
        }
        ++skipped;
        finishOculusBatchTarget(time, false);
    } else {
        ++skipped;
        advance(time, "已手动跳过未确认神瞳");
    }
    return true;
}
}
bool esp_battle_collect_enabled(bool chest){return battleMask.load()&(1u<<chest);}
void esp_battle_collect_set(bool chest,bool enabled){
 std::lock_guard<std::mutex> lock(stateMutex);
 if(enabled&&(!FeatureSession::allowed()||(!chest&&pickupHookState.load()<0)))return;
 const unsigned bit=1u<<chest;
 if(enabled)battleMask.fetch_or(bit);else battleMask.fetch_and(~bit);
 if(chest){battleCollect={};battleChest={};}
 else battlePickupRequests=0;
}
unsigned esp_battle_collect_count(bool chest){
 if(!chest)return battlePickupRequests.load();
 std::lock_guard<std::mutex> lock(stateMutex);return battleCollect.requests;
}
bool esp_battle_pickup_failed(){return pickupHookState.load()<0;}
void esp_anchor_cancel(){
 std::lock_guard<std::mutex> lock(stateMutex);stop("已停止");scanRequested=startRequested=stopRequested=false;
 oculusDecision.requested=OculusRouteControl::Action::None;
 battleMask=0;resetBattleTargets();
}
void esp_anchor_tick(uintptr_t b){
 struct HookDemand{~HookDemand(){SafeHooks::want(SafeHooks::BattlePickup,(battleMask.load()&1)!=0);SafeHooks::want(SafeHooks::OculusReply,running&&oculusObserversInstalled);}} hookDemand;
 if(!needed.load()&&!battleMask.load()&&!rangeEnabled.load())return;
 std::lock_guard<std::mutex> lock(stateMutex);if(!base)base=b;
 if(!needed.load()&&!rangeEnabled.load()){if(battleMask.load()&1)ensurePickupHook(b);tickBattleChest(b);return;}
 if(!needed.load()&&rangeEnabled.load()){
  if((!rangeChests&&!rangeOculi&&!rangePickups)||!rangeGate.due(true,running||scanRequested||startRequested,now()))return;
 }
 // Give the silent traversal exclusive use of the interaction sender.
 if(battleChest.id)battleChest={};
 if(stopRequested){stopRequested=false;scanRequested=startRequested=false;stop("已停止");return;}
 auto time=now();if(running&&time<nextAt)return;
 ConfigSearch::Memory m;if(base!=b||!supported(m)){stop("静默版本校验失败");return;}
 auto g=ptr(m,base+globalsOffset),map=ptr(m,g+0x9170),world=ptr(m,g+0x9070);
 if(!cls(m,map,"IAAIJCMLCGO")||!cls(m,world,"LFEMMJADHPE")){stop("等待场景管理器就绪",rangeEnabled.load()&&scanScope==rangeScope);return;}
 const auto scanScene=sceneId(m,g);if(scanScene)oculusActiveScene=scanScene;
 if(oculusProgressRefresh){
  oculusProgressRefresh=false;loadServerProgress(m,g);
  if(!running&&!scanRequested&&!startRequested&&oculusDecision.requested==OculusRouteControl::Action::None){needed=false;return;}
 }
 if(!running&&oculusDecision.requested!=OculusRouteControl::Action::None){
  const auto uid=localOculusUid(m,g);
  if(!uid||uid!=oculusTargetUid||scanScene!=oculusTargetScene){oculusDecision.clear();message="当前账号或场景已变化，请重新扫描";needed=false;return;}
  handleOculusDecision(time);
  if(!startRequested){needed=false;return;}
 }
 if(!needed.load()&&rangeEnabled.load()&&!prepareAutoRange(m,g,world,time))return;
 auto check=call<UnlockCheck>(unlockedCheck);
 if(scanRequested){
  scanRequested=false;batchActive=false;clearOculusReceipt();points.clear();cursor=0;totalConfigs=0;ok=failed=skipped=removed=reported=confirmedOculi=0;
  serverHints.clear();liveOculusCoordinates.clear();hintedPoints=loadedOculi=0;
  loadServerProgress(m,g);
  if(scanScope==1){oculusTargetUid=progressUid;oculusTargetScene=scanScene;}
  if(!scanScene||(scanScope!=1&&scanScene!=3)){stop("当前地图不支持此路线");return;}
  const auto& route=routeFor(scanScope);
  if(route.source==Source::Imported){
   std::vector<TeleportCoordinates::Position> coordinates;
   const auto kind=scanScope==pickupScope?TargetKind::Pickup:scanScope==0?TargetKind::Chest:scanScope==1?TargetKind::Oculus:TargetKind::Anchor;
   if(!loadImported(route,coordinates,kind!=TargetKind::Anchor))return;
   const auto anchors=kind==TargetKind::Anchor?snapshotAnchors(m,map,check):std::vector<Point>{};
   addImported(coordinates,kind,anchors,scanScope==1?scanScene:3);
   message="已读取 "+std::to_string(coordinates.size())+" 个坐标，待遍历 "+std::to_string(points.size())+" 个目标";
  }else{
   const bool wantChests=includeChests&&(scanScope<0||scanScope==0),wantOculi=includeOculi&&(scanScope<0||scanScope==1),wantAnchors=includeAnchors&&(scanScope<0||scanScope==2);
   if(route.source==Source::Embedded&&(wantOculi||wantChests)){
    initializeCategories();
    if((!progressLoaded&&!loadProgress())||!progressReady){stop("缓存读取失败，请清理缓存或更换分组");return;}
    for(unsigned i=0;i<EmbeddedOculi::count;i++){const auto&c=EmbeddedOculi::points[i];bool chest=EmbeddedOculi::categoryIsChest[c.mapType];
     if((chest?!wantChests:!wantOculi)||!categoriesSelected[c.mapType])continue;
     const uint32_t coordinateScene=EmbeddedOculi::categoryUsesCurrentScene[c.mapType]?scanScene:3;
     if(coordinateScene!=scanScene)continue;
     for(unsigned h=0;h<OculusRoute::heightCount(c.hasHeight);h++){Point p;p.kind=chest?TargetKind::Chest:TargetKind::Oculus;p.source=Source::Embedded;p.coordinateIndex=i;p.heightIndex=h;p.scene=coordinateScene;p.xyz[0]=c.x;p.xyz[1]=OculusRoute::height(c.hasHeight,c.y,h);p.xyz[2]=c.z;points.push_back(p);}
    }
   }else if((wantOculi&&!snapshotCollectibles(m,world,points,false))||(wantChests&&!snapshotCollectibles(m,world,points,true))){
    points.clear();stop("实体列表暂不可用，请重新扫描");return;
   }
   if(wantAnchors)for(const auto& point:snapshotAnchors(m,map,check))if(!point.unlocked&&(!point.tower||includeTowers))points.push_back(point);
   std::sort(points.begin(),points.end(),[](const auto&a,const auto&b){if(a.kind!=b.kind){auto rank=[](TargetKind k){return k==TargetKind::Oculus?0:k==TargetKind::Chest?1:2;};return rank(a.kind)<rank(b.kind);}if(a.source!=b.source)return a.source==Source::Embedded;if(a.source==Source::Embedded)return a.coordinateIndex!=b.coordinateIndex?a.coordinateIndex<b.coordinateIndex:a.heightIndex<b.heightIndex;return a.scene!=b.scene?a.scene<b.scene:a.id<b.id;});
   points.erase(std::unique(points.begin(),points.end(),[](const auto&a,const auto&b){return a.kind==b.kind&&a.scene==b.scene&&a.source==b.source&&(a.source==Source::Embedded?(a.coordinateIndex==b.coordinateIndex&&a.heightIndex==b.heightIndex):a.id==b.id);}),points.end());
   message=scanScope==2?"锚点扫描完成，仅保留未解锁目标":route.source==Source::Embedded?"已加载勾选分类，跳过缓存记录":"扫描完成，仅含已加载目标";
  }
  if((scanScope==1&&!oculusBatchRoute())||scanScope<0)prioritizeOculi(m,g,world);
  if(oculusBatchRoute()&&!prepareOculusBatch(m,world)){stop(message.c_str());return;}
  prepareCheckpoint();needed=false;
 }
 if(startRequested){
  oculusDecision.clear();
  startRequested=false;if(points.empty()){stop("没有可遍历的目标");return;}
  if(scanScope==1&&localOculusUid(m,g)!=progressUid){oculusBatch.ready=false;stop("账号已变化，请重新扫描后继续");return;}
  runAvatar=call<uintptr_t(*)(void*)>(playerGetter)(nullptr);
  runActor=cls(m,runAvatar,"PECHLEKMHDF")?m.value<uint32_t>(runAvatar+0x3f4):0;
  runScene=sceneId(m,g);if(!runActor||(!runScene||(scanScope!=1&&runScene!=3)||points.front().scene!=runScene)){stop("当前角色或地图已变化，请重新扫描");return;}
  runWorld=world;runMap=map;
  if(points.front().kind==TargetKind::Pickup&&m.value<uint32_t>(base+entityById)!=0xd101c3ff){stop("实体拾取入口不可用");return;}
  if(!install(m)){stop("位置上报接入失败，请重启游戏");return;}
  if(std::any_of(points.begin(),points.end(),[](const auto& p){return p.kind==TargetKind::Oculus;}))ensureOculusObservers(m);
  if(scanScope==1)oculusTargetUid=progressUid;
  loadWait();loadGuard();runWaitMs=SilentWait::milliseconds(scanScope==pickupScope?pickupWaitSeconds:waitSeconds);runGuardWaitMs=SilentWait::milliseconds(guardSeconds);releaseGuard();guardWindow.reset();openedCount=0;
  if(oculusBatchRoute()){if(!beginOculusBatch()){stop(message.c_str());return;}}
  cursor=batchActive?0:checkpointScope()?std::min(points.size(),size_t(std::max(1,selectedStart)-1)):0;
  while(!batchActive&&cursor<points.size()&&cachedPoint(points[cursor]))++cursor;
  if(!batchActive&&checkpointScope()&&checkpointPath.empty()){stop("缓存分组不可用，请更换分组");return;}
  if(!persistCursor()){stop("执行进度保存失败，已停止");return;}
  pickupRoute.reset();
  oculusPointProbe.reset();
  pickupUnconfirmed=pickupFastSkipped=0;
  ok=failed=skipped=removed=reported=confirmedOculi=stage=0;pickupSent=false;running=true;nextAt=now();message="正在遍历";needed=true;
  {}
 }
 if(!running)return;time=now();
 auto avatar=call<uintptr_t(*)(void*)>(playerGetter)(nullptr);
 if(!avatar||!CurrentComponents::same(avatar,runAvatar)||runActor!=m.value<uint32_t>(avatar+0x3f4)||
    !CurrentComponents::same(world,runWorld)||!CurrentComponents::same(map,runMap)||runScene!=sceneId(m,g)){stop("角色或场景已改变，等待重新扫描",rangeEnabled.load()&&scanScope==rangeScope);return;}
 if(time<nextAt)return;
 if(handleOculusDecision(time))return;
 if(batchActive){tickOculusBatch(m,g,world,time);return;}
 if(cursor>=points.size()){stop("遍历完成",rangeEnabled.load()&&scanScope==rangeScope);return;}auto&p=points[cursor];
 const auto withinRange=[&](const Point& point){
  if(scanScope!=rangeScope)return true;
  const auto center=call<V(*)(uintptr_t,void*)>(positionGetter)(avatar,nullptr);
  return SilentRouteProgress::within(point.xyz[0],point.xyz[1],point.xyz[2],center.x,center.y,center.z,rangeRadius);
 };
 if(!withinRange(p)){++skipped;advance(time,"目标已超出范围，跳过");return;}
 if(stage==0){
  {std::lock_guard<std::mutex> guard(positionMutex);}
  {}
 }

 if(p.kind==TargetKind::Pickup){
  tickPickup(m,g,world,p,time);
  return;
 }

 std::vector<Point> loaded;
 if(p.kind!=TargetKind::Anchor&&!snapshotCollectibles(m,world,loaded,p.kind==TargetKind::Chest)){stop("实体列表变化，等待重新扫描",rangeEnabled.load()&&scanScope==rangeScope);return;}
 auto found=std::find_if(loaded.begin(),loaded.end(),[&](const auto&t){return t.id==p.id&&t.config==p.config&&t.entity==p.entity;});
 if(p.kind==TargetKind::Oculus&&pickupSent){
  bool confirmed=false;{std::lock_guard<std::mutex> guard(receiptMutex);confirmed=oculusReceipt.confirmed(p.id,p.config,time);}
  if(confirmed){
   if(serverProgressReady&&cacheableOculus(p)){
    const auto& c=EmbeddedOculi::points[p.coordinateIndex];
    if(!serverProgress.mark(c.id,c.mapType,OculusProgress::Status::Confirmed)){stop("神瞳确认记录保存失败，已停止");return;}
   }
   ++confirmedOculi;{}
   if(p.source==Source::Embedded){while(cursor+1<points.size()&&points[cursor+1].source==Source::Embedded&&points[cursor+1].kind==p.kind&&points[cursor+1].coordinateIndex==p.coordinateIndex)++cursor;}
   advance(time,"服务端领取成功并确认拾取，进入下一点");return;
  }
  // PICKUP and interaction responses may arrive in either order. Give both
  // messages the existing bounded readback window instead of advancing early.
  if(found==loaded.end()&&!readback.expired(time)&&oculusObserversInstalled){nextAt=time+100;message="目标已消失，等待服务端领取确认";return;}
 }
 auto confirmOpened=[&](){
  if(p.source==Source::Embedded){const auto&c=EmbeddedOculi::points[p.coordinateIndex];if(!progress.mark(c.id,c.mapType,OculusProgress::Status::Confirmed)){stop("宝箱缓存保存失败，遍历停止");return;}}
  ++openedCount;advance(time,"已确认宝箱开启");
 };
 if(p.kind==TargetKind::Chest&&stage!=0&&stage!=3&&found!=loaded.end()){
  p.state=found->state;if(ChestState::isOpened(p.state)){confirmOpened();return;}
 }
 if(stage==3){
  if(readback.expired(time)&&!(p.kind==TargetKind::Oculus&&patched.load()&&!oculusPointProbe.packetSeen)){++failed;advance(time,patched.load()?"已上报坐标，未找到目标，跳过":"未匹配到角色位置包，跳过");return;}
  if(p.kind==TargetKind::Oculus&&!patched.load()){nextAt=time+50;return;}
  if(p.kind==TargetKind::Oculus){
   if(!oculusPointProbe.packetSeen){
    readback.start(time,std::max<uint64_t>(runWaitMs,OculusRouteControl::emptyRecheckMs+OculusRouteControl::scanIntervalMs));
    deadline=readback.until;
   }
   oculusPointProbe.packet(time);
   if(!oculusPointProbe.due(time)){nextAt=oculusPointProbe.nextSnapshot;return;}
   unsigned nearby=0;
   for(const auto& actual:loaded)nearby+=OculusRouteControl::nearby(p.xyz,actual.xyz);
   oculusPointProbe.observed(time,unsigned(loaded.size()),nearby);
  }
  auto index=OculusRoute::nearest3d(loaded,p.xyz[0],p.xyz[1],p.xyz[2],p.kind==TargetKind::Chest?4.f:OculusRouteControl::scanRadius);
  if(p.kind==TargetKind::Oculus&&index==loaded.size()){
   if(!oculusPointProbe.emptyChecked(time)){
    nextAt=time+OculusRouteControl::scanIntervalMs;
    message="正在复查上报位置30米内的神瞳实体";return;
   }
   ++skipped;advance(time,"上报位置30米内未识别到神瞳，跳过");return;
  }
  if(index<loaded.size()){
   const auto&t=loaded[index];
   if(!withinRange(t)){++skipped;advance(time,"真实目标已超出范围，跳过");return;}
   if(p.kind==TargetKind::Chest&&ChestState::isOpened(t.state)){p.id=t.id;p.config=t.config;p.state=t.state;confirmOpened();return;}
   p.id=t.id;p.config=t.config;p.entity=t.entity;p.state=t.state;for(int i=0;i<3;i++)p.xyz[i]=t.xyz[i];disarm();
   readback.start(time,runWaitMs);
   {std::lock_guard<std::mutex> guard(positionMutex);for(int i=0;i<3;i++)target[i]=p.xyz[i];patched=0;deadline=readback.until;repeatReports=true;armed=1;}
   stage=1;requestAt=0;message="已读到真实目标，准备交互";
  }
  nextAt=time+100;return;
 }
 if(stage==0){
  if(p.kind!=TargetKind::Anchor&&p.source!=Source::Live&&found==loaded.end()){
   oculusPointProbe.reset();
   readback.start(time,runWaitMs);pickupSent=false;requestAt=0;
   // Silent mode uses the same position serializer hook as anchors; no local movement call.
   {std::lock_guard<std::mutex> guard(positionMutex);actorId=runActor;for(int i=0;i<3;i++)target[i]=p.xyz[i];patched=0;deadline=readback.until;repeatReports=true;armed=1;}
   stage=3;message=p.source==Source::Imported?"静默上报导入坐标，等待回读":"静默上报内置坐标，等待回读";nextAt=time+150;return;
  }
  if(p.kind==TargetKind::Anchor&&(p.scene!=3||(p.tower&&!includeTowers)||check(map,p.scene,p.id,nullptr))){++skipped;advance(time,"锚点已解锁或未选择，跳过");return;}
  if(p.kind!=TargetKind::Anchor){
   if(found==loaded.end()){++skipped;advance(time,"目标已不在加载列表，跳过");return;}
   if(p.kind==TargetKind::Chest&&ChestState::isOpened(found->state)){confirmOpened();return;}
   for(int i=0;i<3;i++)p.xyz[i]=found->xyz[i];
   if(!withinRange(p)){++skipped;advance(time,"真实目标已超出范围，跳过");return;}
  }
  readback.start(time,runWaitMs);pickupSent=false;requestAt=0;
  {std::lock_guard<std::mutex> guard(positionMutex);actorId=runActor;for(int i=0;i<3;i++)target[i]=p.xyz[i];patched=0;deadline=readback.until;repeatReports=p.kind!=TargetKind::Anchor;armed=1;}
  stage=1;message="等待位置上报和回读";nextAt=time+100;return;
 }
 if(p.kind!=TargetKind::Anchor&&found==loaded.end()){
  if(pickupSent){++removed;{}if(p.source==Source::Embedded&&p.kind==TargetKind::Oculus){const auto&c=EmbeddedOculi::points[p.coordinateIndex];if(!progress.mark(c.id,c.mapType,OculusProgress::Status::RemovedUnconfirmed)){stop("记录保存失败，遍历停止");return;}}}else ++skipped;advance(time,pickupSent?"请求后目标消失，未确认成功":"目标提前消失，跳过");return;
 }
 if(p.kind==TargetKind::Anchor&&stage==2&&check(map,p.scene,p.id,nullptr)){p.unlocked=true;++ok;advance(time,"解锁回读成功");return;}
 if(p.kind==TargetKind::Chest&&stage==5){
  if(guardWindow.waiting(time)){nextAt=time+100;return;}
  releaseGuard();
  if(ChestState::isLocked(p.state)){++failed;advance(time,"等待后宝箱仍锁定，跳过");return;}
  readback.start(time,runWaitMs);requestAt=0;stage=1;
  {std::lock_guard<std::mutex>guard(positionMutex);patched=0;deadline=readback.until;armed=1;repeatReports=true;}
  message="镇守等待结束，准备开箱";nextAt=time+100;return;
 }
 if(p.kind==TargetKind::Chest&&stage==1&&patched.load()>0&&ChestState::isLocked(p.state)){
  if(scanScope==rangeScope){++skipped;advance(time,"宝箱已锁定，跳过");return;}
  if(guardEnabled&&guardWindow.start(p.state,time,runGuardWaitMs)){
   esp_chest_guard_aura(1,p.xyz[0],p.xyz[1],p.xyz[2]);stage=5;deadline=time+runGuardWaitMs+runWaitMs;message="宝箱锁定：临时启用100米光环，等待回读";nextAt=time+100;return;
  }
  ++failed;advance(time,"宝箱锁定，跳过");return;
 }
 if(readback.expired(time)){
  ++failed;
  if(p.kind==TargetKind::Oculus&&scanScope==1){
   pauseOculusTarget(*found,false,"发现神瞳，但未能完成领取确认");return;
  }
  advance(time,patched.load()?"交互回读超时，跳过":"未匹配到角色位置包，跳过");return;
 }
 if(p.kind==TargetKind::Chest&&stage==4){
  if(time<requestAt){nextAt=requestAt;return;}
  auto sender=ptr(m,g+0x8e80);if(!cls(m,sender,"DHABIHPMOAH")){stop("开箱请求入口不可用");return;}
  if(p.state==ChestState::unknown||ChestState::isLocked(p.state)){++failed;advance(time,"宝箱状态已变化，跳过");return;}
  requestChest(sender,p,false);
  pickupSent=true;++reported;stage=2;message="已调用完成开箱，等待回读";nextAt=time+100;return;
 }
 if(stage==1&&patched.load()>0){
  auto sender=ptr(m,g+0x8e80);if(!cls(m,sender,"DHABIHPMOAH")){stop("请求发送接口不可用");return;}
  if(p.kind==TargetKind::Anchor){
   auto config=call<uintptr_t(*)(uintptr_t,uint32_t,uint32_t,void*)>(mapFind)(map,p.scene,p.id,nullptr);
   auto meta=ptr(m,base+unlockType);
   if(!meta||!config||!CurrentComponents::same(config,p.entity)){stop("解锁请求类型或锚点配置不可用");return;}
   auto req=call<uintptr_t(*)(uintptr_t)>(allocateMessage)(meta);if(!cls(m,req,"GCEKCJAIINJ")){stop("解锁请求类型不匹配");return;}
   *reinterpret_cast<uint32_t*>(req+0x18)=p.scene;*reinterpret_cast<uint32_t*>(req+0x1c)=p.id;
   call<void(*)(uintptr_t,uintptr_t,bool,void*)>(sendMessage)(sender,req,false,nullptr);++reported;{}stage=2;message="已调用解锁，等待回读";
  }else if(p.kind==TargetKind::Chest){
   if(!requestAt){requestAt=time+500;nextAt=requestAt;return;}if(time<requestAt)return;
   if(!ChestOpenRequest::canStart(time,readback.until)){++failed;advance(time,"等待窗口不足，跳过宝箱");return;}
   if(p.state==ChestState::unknown){++failed;advance(time,"宝箱状态未读到，跳过");return;}
   requestChest(sender,p,true);
   stage=4;requestAt=now()+ChestOpenRequest::finishDelayMs;nextAt=requestAt;message="已调用开始开箱，等待完成调用";return;
  }else{
   if(!requestAt){requestAt=time+500;nextAt=requestAt;return;}if(time<requestAt)return;
   // The state mutex excludes cancellation during this call. Use the live snapshot identity above.
   if(!requestOculus(sender,p)){
    if(scanScope==1)pauseOculusTarget(p,false,"发现神瞳，但领取请求校验未通过");
    else stop("拾取请求校验失败");
    return;
   }
   ++reported;pickupSent=true;stage=2;message="已调用一次拾取，等待回读";
  }
 }
 nextAt=time+100;
}
extern "C" int esp_silent_current_point(float*out){if(!out)return 0;std::lock_guard<std::mutex>lock(stateMutex);if(!running||cursor>=points.size())return 0;for(int i=0;i<3;i++)out[i]=points[cursor].xyz[i];return 1;}

extern "C" int esp_silent_port_transport(uintptr_t module){if(!FeatureSession::allowed()||!esp_game_build_supported(module)||(base&&base!=module))return 0;base=module;ConfigSearch::Memory m;return install(m)?1:0;}

void samsara_silent_command(int scope,int action,float wait,float radius,const char* filename){
 std::lock_guard<std::mutex> lock(stateMutex);
 if(action==2){stopRequested=true;needed=true;return;}
 if((scope!=2&&scope!=3)||running||scanRequested||startRequested)return;
 initializeCategories();loadWait();loadGuard();
 waitSeconds=pickupWaitSeconds=SilentWait::normalized(wait);
 if(scope==3&&(!filename||!filename[0])){
  stop("Live silent pickup",true);scanScope=rangeScope;rangeEnabled=true;rangePickups=true;rangeOculi=false;
  rangeRadius=std::clamp(radius,1.f,300.f);rangeGate.reset();rangeWorld=0;rangeActor=0;points.clear();cursor=0;checkpointPath.clear();needed=false;return;
 }
 std::string imported;
 if(filename&&(strchr(filename,',')||strchr(filename,';')||strchr(filename,' '))){
  std::istringstream list(filename);std::string line;std::vector<TeleportCoordinates::Position> coordinates;
  while(std::getline(list,line,';')){if(line.empty())continue;if(!TeleportCoordinates::appendPlain(line,coordinates)||coordinates.size()>100){message="Invalid coordinates: use x,y,z; x,y,z";return;}}
  if(coordinates.empty()){message="No coordinates";return;}
  imported=scope==3?"user-pickup-route.txt":"user-anchor-route.txt";
  std::ofstream output(GameStoragePaths::esp(imported.c_str()));
  for(auto p:coordinates)output<<std::setprecision(9)<<p.x<<','<<p.y<<','<<p.z<<'\n';
  if(!output){message="Cannot save private coordinates";return;}filename=imported.c_str();
 }
 auto& route=routeFor(scope);
 if(filename&&filename[0]){std::string name=filename;if(name.find('/')!=std::string::npos||name.find('\\')!=std::string::npos||name.find("..")!=std::string::npos){message="Invalid coordinate filename";return;}route.source=Source::Imported;route.filename=name;}
 else route.source=Source::Live;
 rangeEnabled=false;scanScope=scope;scanRequested=true;startRequested=action==0;needed=true;
}
std::string samsara_silent_status(){std::lock_guard<std::mutex> lock(stateMutex);return message;}
unsigned samsara_silent_count(){std::lock_guard<std::mutex> lock(stateMutex);return reported;}

void samsara_silent_options(float wait,float radius){
 std::lock_guard<std::mutex> lock(stateMutex);
 waitSeconds=pickupWaitSeconds=SilentWait::normalized(wait);rangeRadius=std::clamp(radius,1.f,300.f);
}
