#include "game_storage_paths.h"
#pragma once
// Included inside current_silent.cpp's private namespace after its validated
// memory, position-report and interaction adapters. No item/widget-use API.
std::string oculusProgressGroup;
bool oculusReplaySkipped = false;
struct OculusBatchRun {
 std::vector<OculusBatch::Anchor> anchors;
 std::vector<OculusBatch::Region> regions;
 std::vector<std::string> groups;
 OculusBatch::Queue queue;
 std::set<size_t> contradicted;
 std::set<std::tuple<uint32_t,uint32_t,uintptr_t>> attempted;
 std::string path;uint64_t signature=0;
 bool ready=false,replaySkipped=false;int phase=0;size_t region=0,anchor=0,roundTotal=0;
 size_t probeMember=0;
 std::array<float,3> probePosition{};
 OculusRouteControl::Probe probe;
 uint64_t probeUntil=0,hardUntil=0,reportAt=0,scanAt=0;
 uint64_t settleDelay=0;
 Point targetPoint;
 unsigned calls=0,confirmed=0,unconfirmed=0,regionsTried=0;
 unsigned positionTimeouts=0;
 uint64_t progressRevision=0;
 OculusJournal::Stats progressStats;
};
OculusBatchRun oculusBatch;
std::string batchJournalGroup(size_t index) {
 return (oculusBatch.replaySkipped ? "r_" : "") + oculusBatch.groups[index];
}
bool batchAnchorHandled(size_t index){
 return oculusJournalReady&&index<oculusBatch.groups.size()&&
  oculusJournal.contains(batchJournalGroup(index),oculusBatch.anchors[index].key);
}
bool batchMark(size_t index,OculusJournal::Status status){
 if(!oculusJournalReady)return true;
 if(!oculusJournal.mark(batchJournalGroup(index),oculusBatch.anchors[index].key,status)){
  stop("坐标进度保存失败，已停止");return false;
 }
 return true;
}
OculusJournal::Stats batchStats(){
 if(oculusJournalReady&&oculusBatch.progressRevision==oculusJournal.revision())return oculusBatch.progressStats;
 OculusJournal::Stats stats;
 for(size_t i=0;i<oculusBatch.anchors.size();++i){
  stats.processed+=batchAnchorHandled(i);
  if(oculusJournalReady){
   stats.skipped+=oculusJournal.has(batchJournalGroup(i),oculusBatch.anchors[i].key,OculusJournal::Status::Skipped);
   stats.confirmed+=oculusJournal.has(batchJournalGroup(i),oculusBatch.anchors[i].key,OculusJournal::Status::Confirmed);
  }
 }
 oculusBatch.progressRevision=oculusJournalReady?oculusJournal.revision():0;
 oculusBatch.progressStats=stats;return stats;
}
bool oculusBatchGrouping=true;float oculusBatchRadius=200.f;
bool oculusBatchSettingsLoaded=false;
void loadOculusBatchSettings(){
 if(oculusBatchSettingsLoaded)return;oculusBatchSettingsLoaded=true;
#if !defined(MODGLASS_OCULUS_BATCH_TEST)
 FILE* f=fopen(GameStoragePaths::esp("oculus_batch_settings.cfg"),"r");
 if(f){int group=1;float radius=200.f;if(fscanf(f,"%d %f",&group,&radius)==2&&(group==0||group==1)&&std::isfinite(radius)&&radius>=100&&radius<=500){oculusBatchGrouping=group;oculusBatchRadius=radius;}fclose(f);}
#endif
}
void saveOculusBatchSettings(){
#if !defined(MODGLASS_OCULUS_BATCH_TEST)
 FILE* f=fopen(GameStoragePaths::esp("oculus_batch_settings.cfg"),"w");
 if(f){fprintf(f,"%d %.1f\n",int(oculusBatchGrouping),oculusBatchRadius);fclose(f);}
#endif
}
bool oculusBatchRoute(){return scanScope==1;}
std::array<float,3> batchPosition(const Point& p){return {p.xyz[0],p.xyz[1],p.xyz[2]};}
bool batchAnchorVerified(size_t index){
 return serverProgressReady&&!oculusBatch.contradicted.count(index)&&
  serverProgress.contains(oculusBatch.anchors[index].key,false);
}
bool batchRegionVerified(size_t region){
 for(auto index:oculusBatch.regions[region].members)if(!batchAnchorVerified(index))return false;return true;
}
bool batchRegionHandled(size_t region){
 for(auto index:oculusBatch.regions[region].members)if(!batchAnchorHandled(index))return false;return true;
}
bool prepareOculusBatch(ConfigSearch::Memory& m,uintptr_t world){
 loadOculusBatchSettings();
 oculusBatch.ready=false;oculusBatch.anchors.clear();oculusBatch.groups.clear();oculusBatch.regions.clear();oculusBatch.contradicted.clear();oculusBatch.path.clear();
 oculusBatch.progressRevision=0;
 oculusBatch.replaySkipped=oculusReplaySkipped;
 if(!progressUid||!serverProgressReady){message="等待账号确认缓存就绪后重新扫描";return false;}
#if !defined(MODGLASS_OCULUS_BATCH_TEST)
 if(!oculusJournalReady){message="坐标进度读取失败，请重试";return false;}
#endif
 for(size_t i=0;i<points.size();i++){
  const auto& p=points[i];if(p.kind!=TargetKind::Oculus)continue;
  OculusBatch::Anchor a;a.point=i;a.scene=p.scene;a.xyz=batchPosition(p);
  if(p.source==Source::Embedded){
   const auto& c=EmbeddedOculi::points[p.coordinateIndex];
   a.xyz={c.x,OculusRoute::height(c.hasHeight,c.y,p.heightIndex),c.z};
   a.key=c.id;if(!c.hasHeight)a.key+="_h"+std::to_string(p.heightIndex);
   a.key=OculusJournal::embeddedKey(a.key,p.scene);
  }else{
   SilentRouteProgress::Digest d;d.add(a.scene);for(float f:a.xyz)d.add(f);
   a.key=OculusJournal::coordinate(p.scene,p.xyz);
  }
  oculusBatch.anchors.push_back(std::move(a));
  oculusBatch.groups.push_back(p.source==Source::Embedded?OculusJournal::category(EmbeddedOculi::points[p.coordinateIndex].mapType,p.scene):p.source==Source::Live?"live":"");
 }
 if(routeFor(1).source==Source::Imported){
  std::vector<std::array<float,3>> positions;for(const auto& a:oculusBatch.anchors)positions.push_back(a.xyz);
  const auto group=OculusJournal::imported(routeFor(1).filename,positions,points.empty()?3:points.front().scene);
  if (!oculusProgressGroup.empty() && oculusProgressGroup != group) {
    oculusProgressGroup = group;
    oculusReplaySkipped = false;
    oculusBatch.replaySkipped = false;
  }
  for(auto& value:oculusBatch.groups)value=group;
  for(auto& anchor:oculusBatch.anchors)anchor.key=group+"_"+anchor.key;
 }
 // Form imported identities from the full file before selecting a replay subset.
 std::vector<OculusBatch::Anchor> selectedAnchors;
 std::vector<std::string> selectedGroups;
 for(size_t i=0;i<oculusBatch.anchors.size();++i){
  const auto& group=oculusBatch.groups[i];
  const bool selected=oculusProgressGroup.empty()||oculusProgressGroup==group;
  const bool skipped=oculusJournalReady&&oculusJournal.has(group,oculusBatch.anchors[i].key,OculusJournal::Status::Skipped);
  if(selected&&(!oculusBatch.replaySkipped||skipped)){
   selectedAnchors.push_back(std::move(oculusBatch.anchors[i]));
   selectedGroups.push_back(group);
  }
 }
 oculusBatch.anchors=std::move(selectedAnchors);
 oculusBatch.groups=std::move(selectedGroups);
 if(oculusBatch.anchors.empty()){message=oculusBatch.replaySkipped?"没有手动跳过的坐标":"没有可遍历的神瞳坐标";return false;}
 const float radius=oculusBatchGrouping?oculusBatchRadius:0.f;
 if(!OculusBatch::plan(oculusBatch.anchors,radius,oculusBatch.regions)){message="区域坐标无效或数量超过20000";return false;}
 oculusBatch.signature=OculusBatch::signature(oculusBatch.anchors,radius,std::to_string(int(routeFor(1).source))+routeFor(1).filename);
 if(oculusBatch.replaySkipped){SilentRouteProgress::Digest digest;digest.add(oculusBatch.signature);digest.text("skipped-replay");oculusBatch.signature=digest.value;}
#if defined(MODGLASS_OCULUS_BATCH_TEST)
 const std::string prefix=oculusBatchTestPrefix;
#else
 const std::string prefix=GameStoragePaths::esp("oculus_batch72_");
#endif
 oculusBatch.path=prefix+cacheProfile+"_"+std::to_string(progressUid)+"_"+std::to_string(oculusBatch.signature)+".txt";
 const auto state=oculusBatch.queue.open(oculusBatch.path,oculusBatch.signature,oculusBatch.regions.size());
 if(state==OculusBatch::Read::Invalid){message="区域进度读取失败，请重置区域队列";return false;}
 std::vector<Point> live;
 const bool hasCache=std::any_of(oculusBatch.anchors.begin(),oculusBatch.anchors.end(),[](const auto& a){return serverProgress.contains(a.key,false);});
 if(hasCache&&snapshotCollectibles(m,world,live,false))for(size_t i=0;i<oculusBatch.anchors.size();i++){
  if(!serverProgress.contains(oculusBatch.anchors[i].key,false))continue;
  for(const auto& p:live)if(OculusBatch::distance(oculusBatch.anchors[i].xyz,batchPosition(p))<=64.){oculusBatch.contradicted.insert(i);break;}
 }
 auto handled=[](size_t region){
  for(auto i:oculusBatch.regions[region].members)if(!batchAnchorHandled(i)&&!batchAnchorVerified(i))return false;
  return true;
 };
 for(size_t i=0;i<oculusBatch.anchors.size();++i)if(!batchAnchorHandled(i)&&batchAnchorVerified(i)&&!batchMark(i,OculusJournal::Status::Confirmed))return false;
 if(!oculusBatch.queue.reconcile(handled)){message="区域进度保存失败";return false;}
 oculusBatch.ready=true;
 message="区域计划已加载，继续未扫描区域；不确定区域保留复查";return true;
}
void batchArmPosition(const std::array<float,3>& xyz,uint64_t until){
 std::lock_guard<std::mutex> guard(positionMutex);actorId=runActor;
 std::copy(xyz.begin(),xyz.end(),target);patched=0;deadline=until;repeatReports=true;armed=1;
}
void finishOculusBatchRegion(uint64_t time);
uint64_t oculusBatchWaitMs() {
    return OculusRouteControl::waitBudget(runWaitMs);
}
void beginOculusBatchProbe(uint64_t time,bool drain=false) {
    auto& b = oculusBatch;
    while(!drain&&b.probeMember<b.regions[b.region].members.size()&&batchAnchorHandled(b.regions[b.region].members[b.probeMember]))++b.probeMember;
    if(b.probeMember>=b.regions[b.region].members.size()){finishOculusBatchRegion(time);return;}
    const auto anchor = b.regions[b.region].members[b.probeMember];
    cursor = b.anchors[anchor].point;
    b.probePosition = b.anchors[anchor].xyz;
    oculusDecision.refresh(b.probePosition.data());
    oculusTargetUid=progressUid;
    b.probe.reset();
    b.probe.emptyGrace=0;
    b.settleDelay = drain ? 0 : OculusRouteControl::positionSettleMs;
    b.probeUntil = 0;
    b.hardUntil = time + oculusBatchWaitMs();
    b.scanAt = 0;
    b.phase = 1;
    batchArmPosition(b.probePosition, b.hardUntil);
    message = "正在上报坐标并扫描30米内神瞳";
    nextAt = time + 50;
}
void nextOculusBatchProbe(uint64_t time) {
    clearOculusReceipt();
    disarm();
    ++oculusBatch.probeMember;
    if (oculusBatch.probeMember < oculusBatch.regions[oculusBatch.region].members.size()) {
        beginOculusBatchProbe(time);
    } else {
        finishOculusBatchRegion(time);
    }
}
bool beginOculusBatch(){
 if(!oculusBatch.ready)return false;
 if(oculusJournalReady&&!oculusBatch.queue.reconcile([](size_t region){
  for(auto index:oculusBatch.regions[region].members)if(!batchAnchorHandled(index))return false;return true;
 })){message="进度恢复失败";return false;}
 oculusBatch.queue.beginRound();oculusBatch.phase=0;
 oculusBatch.roundTotal=oculusBatch.queue.remainingThisRound();
 oculusBatch.calls=oculusBatch.confirmed=oculusBatch.unconfirmed=oculusBatch.regionsTried=0;
 oculusBatch.positionTimeouts=0;
 if(!oculusBatch.queue.remainingThisRound()){message="该路线坐标已处理，可在分类／文件下清理进度后重跑";return false;}
 batchActive=true;return true;
}
void finishOculusBatchRegion(uint64_t time){
 clearOculusReceipt();disarm();
 if(!oculusBatch.queue.finish(oculusBatch.region,oculusJournalReady?batchRegionHandled(oculusBatch.region):batchRegionVerified(oculusBatch.region))){stop("区域进度保存失败，已停止");return;}
 ++oculusBatch.regionsTried;oculusBatch.phase=0;nextAt=time+50;
 message="区域扫描结束，已保存每个坐标的处理进度";
}
// Search the reported position's neighborhood. Historical coordinates only
// select the nearest ledger entry; their 8 m correlation is not an entity filter.
bool batchFindTarget(const std::vector<Point>& live,Point& out,size_t& anchor){
 for(const auto& actual:live){
  if(oculusBatch.attempted.count({actual.id,actual.config,actual.entity}))continue;
  if(!OculusRouteControl::nearby(oculusBatch.probePosition.data(),actual.xyz))continue;
  double nearest=1e30;size_t best=oculusBatch.anchors.size();
  for(size_t index=0;index<oculusBatch.anchors.size();++index){
   const double d=OculusBatch::distance(oculusBatch.anchors[index].xyz,batchPosition(actual));
   if(d<=nearest){nearest=d;best=index;}
  }
  if(best==oculusBatch.anchors.size())continue;
  anchor=best;out=points[oculusBatch.anchors[best].point];
  if(oculusJournalReady&&oculusJournal.contains("m_"+batchJournalGroup(best),OculusJournal::coordinate(actual.scene,actual.xyz)))continue;
  out.id=actual.id;out.config=actual.config;out.entity=actual.entity;
  std::copy(std::begin(actual.xyz),std::end(actual.xyz),out.xyz);
  oculusBatch.contradicted.insert(best);return true;
 }
 return false;
}
bool batchCanConfirmAnchor(size_t index,const Point& actual){
 if(OculusBatch::distance(oculusBatch.anchors[index].xyz,batchPosition(actual))>1.)return false;
 if(actual.source==Source::Embedded&&!cacheableOculus(actual))return false;
 for(size_t i=0;i<oculusBatch.anchors.size();i++)if(i!=index&&
   oculusBatch.anchors[i].scene==actual.scene&&OculusBatch::distance(oculusBatch.anchors[i].xyz,batchPosition(actual))<=64.)return false;
 return true;
}
void finishOculusBatchTarget(uint64_t time,bool confirmed){
 if(confirmed){
  ++confirmedOculi;++oculusBatch.confirmed;
  if(batchCanConfirmAnchor(oculusBatch.anchor,oculusBatch.targetPoint)){
   const auto& a=oculusBatch.anchors[oculusBatch.anchor];const auto& p=oculusBatch.targetPoint;
   const unsigned category=p.source==Source::Embedded?EmbeddedOculi::points[p.coordinateIndex].mapType:0;
   if(!serverProgress.mark(a.key,category,OculusProgress::Status::Confirmed)){stop("神瞳确认记录保存失败，已停止");return;}
   oculusBatch.contradicted.erase(oculusBatch.anchor);
   if(!batchMark(oculusBatch.anchor,OculusJournal::Status::Confirmed))return;
  }
 }else ++oculusBatch.unconfirmed;
 clearOculusReceipt();disarm();beginOculusBatchProbe(time,true);
}
void tickOculusBatch(ConfigSearch::Memory& m,uintptr_t globals,uintptr_t world,uint64_t time){
 auto& b=oculusBatch;
 if(oculusDecision.waiting)return;
 if(b.phase==0){
  if(!b.queue.remainingThisRound()){
   stop(b.queue.retry()?"本轮结束，仍有位置上报未完成的坐标":"当前路线坐标已处理");return;
  }
  b.region=b.queue.next();if(b.region>=b.regions.size()){stop("区域进度无效，已停止");return;}
  b.attempted.clear();b.probeMember=0;
  beginOculusBatchProbe(time);return;
 }
 if(b.phase==1){
  if(!patched.load()){
   if (time >= b.hardUntil) {
       ++failed;
       ++b.positionTimeouts;
       // Keep this coordinate unhandled so Continue can retry just this point.
       // A missing packet must never discard the other members of the region.
       nextOculusBatchProbe(time);
       return;
   }
   nextAt=time+50;return;
  }
  b.probe.packet(time);b.phase=2;b.scanAt=0;
  b.probeUntil = time + b.settleDelay;
  b.hardUntil = std::max(b.hardUntil, b.probeUntil + 1000);
  deadline = b.hardUntil;
 }
 if(b.phase==2){
  if (time < b.probeUntil) {
      nextAt = b.probeUntil;
      message = "位置包已匹配，等待实体状态稳定";
      return;
  }
  if(!b.probe.due(time)){nextAt=b.probe.nextSnapshot;return;}
  std::vector<Point> live;
  if(!snapshotCollectibles(m,world,live,false)){
   if(time>=b.hardUntil){stop("神瞳实体列表持续不可用，请重新扫描");return;}
   nextAt=time+OculusRouteControl::scanIntervalMs;return;
  }
  unsigned nearby=0;for(const auto& actual:live)nearby+=OculusRouteControl::nearby(b.probePosition.data(),actual.xyz);
  b.probe.observed(time,unsigned(live.size()),nearby);
  if(!batchFindTarget(live,b.targetPoint,b.anchor)){
   if(!b.probe.emptyChecked(time)){nextAt=b.probe.nextSnapshot;message="正在连续复查上报位置30米内神瞳";return;}
   if(!batchMark(b.regions[b.region].members[b.probeMember],OculusJournal::Status::Scanned))return;
   nextOculusBatchProbe(time);return;
  }
  b.attempted.insert({b.targetPoint.id,b.targetPoint.config,b.targetPoint.entity});
  oculusDecision.refresh(b.targetPoint.xyz);oculusTargetUid=progressUid;
  readback.start(time,oculusBatchWaitMs());b.reportAt=0;b.phase=3;
  batchArmPosition(batchPosition(b.targetPoint),readback.until);
  message="已找到真实神瞳，等待位置回读";nextAt=time+50;return;
 }
 if(b.phase==3){
  if(!patched.load()){
   if(readback.expired(time)){++failed;pauseOculusTarget(b.targetPoint,true,"发现神瞳，但位置上报未能完成领取");return;}
   nextAt=time+50;return;
  }
  if (!b.reportAt) {
      // A packet matched near the position deadline still gets time to submit
      // the interaction. Receipt waiting starts separately after submission.
      b.reportAt = time + 100;
      readback.start(time, oculusBatchWaitMs());
      deadline = readback.until;
  }
  std::vector<Point> live;
  if(!snapshotCollectibles(m,world,live,false)){finishOculusBatchTarget(time,false);return;}
  const auto& wanted=b.targetPoint;
  auto actual=std::find_if(live.begin(),live.end(),[&](const auto& p){return p.id==wanted.id&&p.config==wanted.config&&CurrentComponents::same(p.entity,wanted.entity);});
  if(actual==live.end()){finishOculusBatchTarget(time,false);return;}
  if(readback.expired(time)){++failed;pauseOculusTarget(*actual,true,"发现神瞳，但位置上报未能完成领取");return;}
  if(time<b.reportAt){nextAt=b.reportAt;return;}
  // A moving/replaced entity must be reported at its newly observed position.
  if(OculusBatch::distance(batchPosition(*actual),batchPosition(wanted))>1.){pauseOculusTarget(*actual,true,"神瞳位置已变化，领取未确认");return;}
  const auto sender=ptr(m,globals+0x8e80);
  if(!cls(m,sender,"DHABIHPMOAH")){stop("神瞳交互入口不可用");return;}
  readback.start(time,oculusBatchWaitMs());deadline=readback.until;
  if(!requestOculus(sender,b.targetPoint)){pauseOculusTarget(b.targetPoint,true,"发现神瞳，但领取请求校验未通过");return;}
  ++reported;++b.calls;b.phase=4;message="已请求领取真实神瞳，等待服务端确认";nextAt=time+50;return;
 }
 if(b.phase==4){
  bool confirmed=false;{std::lock_guard<std::mutex> guard(receiptMutex);confirmed=oculusReceipt.confirmed(b.targetPoint.id,b.targetPoint.config,time);}
  if(confirmed){finishOculusBatchTarget(time,true);return;}
  if(readback.expired(time)){
   std::vector<Point> live;
   if(!snapshotCollectibles(m,world,live,false)){stop("神瞳实体列表暂不可用，请重新扫描");return;}
   const auto& wanted=b.targetPoint;
   const auto actual=std::find_if(live.begin(),live.end(),[&](const auto& p){return p.id==wanted.id&&p.config==wanted.config&&CurrentComponents::same(p.entity,wanted.entity);});
   if(actual==live.end()){finishOculusBatchTarget(time,false);return;}
   pauseOculusTarget(*actual,true,"发现神瞳，但未收到完整领取确认");return;
  }
  nextAt=time+50;
 }
}
