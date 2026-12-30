#include "entity/features/SpawnLayout.hpp"
#include "entity/features/current_spawn.h"
#include "entity/features/PositionEditor.hpp"
#include "entity/features/aura_options.h"
#include <fstream>
#include <iostream>
#include <iterator>
#include <cstdlib>
int checks=0;
void check(bool value,const char* reason){if(!value){std::cerr<<reason<<'\n';std::exit(1);}++checks;}
int main(int argc,char** argv){
 float frequency=0;
 check(AuraOptions::parseFrequency("37.5",frequency)&&frequency==37.5f,"custom decimal aura frequency");
 check(!AuraOptions::parseFrequency("NaN",frequency)&&!AuraOptions::parseFrequency("0",frequency)&&!AuraOptions::parseFrequency("1001",frequency),"invalid custom frequency rejected");
 for(int aura=0;aura<2;++aura){
  AuraOptions::configure(aura,AuraOptions::TargetLimit,100);
  check(AuraOptions::config(aura).limit==100,"both auras accept more than former target limits");
  AuraOptions::configure(aura,AuraOptions::TargetLimit,0);
  check(AuraOptions::capacity(100000,AuraOptions::config(aura).limit),"zero means all current targets");
  AuraOptions::configure(aura,AuraOptions::Frequency,120);
  check(AuraOptions::config(aura).frequency==120,"backend no longer clamps frequency to 10 Hz");
 }
 check(AuraOptions::capacity(99,100)&&!AuraOptions::capacity(100,100),"explicit target limit applies exactly");
 PositionEditor::Placement placement;placement.origin={10,20,30};
 placement.transform={{1,2,3},90,2};placement.world=1;placement.scene=2;placement.anchored=true;
 auto transformed=PositionEditor::place({1,2,3},placement);
 check(std::fabs(transformed.x-17)<.001f&&std::fabs(transformed.y-26)<.001f&&std::fabs(transformed.z-31)<.001f,"preview and spawn share translation rotation scale");
 check(PositionEditor::matches(placement,1,2)&&!PositionEditor::matches(placement,1,3)&&!PositionEditor::matches(placement,2,2),"stale preview world and scene rejected");
 check(std::fabs(PositionEditor::drag(50,0,{.5f,.5f,1},{.6f,.5f,1},1000,500)-.5f)<.001f,"horizontal drag to world units");
 check(std::fabs(PositionEditor::drag(0,-50,{.5f,.5f,1},{.5f,.4f,1},1000,500)-1)<.001f,"vertical drag uses screen axis direction");
 check(PositionEditor::drag(50,50,{.5f,.5f,1},{.5f,.5f,1},1000,500)==0,"camera aligned axis cannot divide by zero");
 SpawnLayout::Layout preview;preview.id=1;preview.points={{0,0,0},{1,1,1}};
 PositionEditor::select(preview,"test.json");
 PositionEditor::configure(true,{});
 auto project=[](PositionEditor::Point p,PositionEditor::Point& screen){screen={p.x*.01f,p.y*.01f,1};return true;};
 PositionEditor::sample(1,2,{10,20,30},project);
 auto first=PositionEditor::snapshot();check(first.ready&&first.points.size()==2&&first.placement.origin.x==10,"world preview projects selected points");
 PositionEditor::sample(1,2,{99,99,99},project);
 check(PositionEditor::snapshot().placement.origin.x==10,"walking does not move fixed editor origin");
 PositionEditor::sample(1,3,{99,99,99},project);
 check(PositionEditor::snapshot().placement.origin.x==99,"scene change resets origin");
 PositionEditor::reset();check(!PositionEditor::placement().anchored,"recenter invalidates old anchor");
 PositionEditor::configure(false,{});check(!PositionEditor::snapshot().enabled,"disabling editor removes overlay");
 SpawnRuntime::Detail::Queue queue;SpawnRuntime::Request request;request.configId=73046005;
 for(unsigned i=0;i<20;++i){
  check(queue.push(request,1,i),"repeat spawn accepts fresh request with same ID");
  SpawnRuntime::Detail::QueuedRequest job;check(queue.pop(1,job)&&job.request.configId==73046005,"repeat request consumed once");
 }
 check(queue.push(request,1,100000),"existing records do not limit new generation");
 SpawnLayout::Layout layout;
 check(SpawnLayout::parse(R"({"configid":73046005,"entities":[{"x":0,"y":13.2,"z":0},{"z":0,"x":64.2,"y":18.6}]})",layout),"valid layout");
 check(layout.id==73046005&&layout.points.size()==2&&layout.points[1].x>64,"preserve IDs and coordinates");
 for(auto text:{
  R"({"configid":0,"entities":[{"x":0,"y":0,"z":0}]})",
  R"({"configid":4294967296,"entities":[{"x":0,"y":0,"z":0}]})",
  R"({"configid":1.5,"entities":[{"x":0,"y":0,"z":0}]})",
  R"({"configid":1,"entities":[]})",
  R"({"configid":1,"entities":[{"x":0,"y":0}]})",
  R"({"configid":1,"entities":[{"x":0,"x":0,"z":0}]})",
  R"({"configid":1,"entities":[{"x":1e999,"y":0,"z":0}]})",
  R"({"configid":1,"entities":[{"x":10001,"y":0,"z":0}]})",
  R"({"configid":1,"entities":[{"x":NaN,"y":0,"z":0}]})",
  R"({"configid":1,"entities":[{"x":01,"y":0,"z":0}]})",
  R"({"configid":1,"entities":[{"x":0,"y":0,"z":0},]})",
  R"({"configid":1,"configid":2})",
  R"({"configid":1,"entities":[{"x":0,"y":0,"z":0}]}junk)"
 })check(!SpawnLayout::parse(text,layout),"reject malformed layout");
 check(layout.id==73046005&&layout.points.size()==2,"failed parse preserves prior layout");
 check(SpawnLayout::parse(R"({"entities":[{"y":-1e1,"z":2.5,"x":0}],"configid":4294967295})",layout)&&layout.id==UINT32_MAX&&layout.points[0].y==-10,"order exponent and full uint32");
 std::string dense=R"({"configid":1,"entities":[)";
 for(size_t i=0;i<60000;++i){if(i)dense+=',';dense+=R"({"x":0,"y":0,"z":0})";}
 check(SpawnLayout::parse(dense+"]}",layout)&&layout.points.size()==60000,"layout above former point and byte limits");
 check(SpawnLayout::parse(dense+R"(,{"x":0,"y":0,"z":0}]})",layout)&&layout.points.size()==60001,"additional point is accepted");
 if(argc>1){
  std::ifstream file(argv[1],std::ios::binary);std::string text((std::istreambuf_iterator<char>(file)),{});
  check(SpawnLayout::parse(text,layout)&&layout.id==73046005&&layout.points.size()==664,"user file with 664 points");
 }
 std::cout<<"PASS "<<checks<<" spawn layout checks\n";
}
