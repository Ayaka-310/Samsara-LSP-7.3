#pragma once
#include "../entity/features/PositionEditor.hpp"
extern S layoutPickerStatus;
struct EditorRegion {float x,y,w,h;int action;};
vector<EditorRegion> editorRegions;
int editorSelected=-1;
float editorInitial=0,editorWidth=0,editorHeight=0;
PositionEditor::Frame editorDragFrame;
Row* editorRow(){
 for(auto& panel:panels)for(auto& row:panel.rows)if(row.id=="Entity Spawn")return &row;
 return nullptr;
}
void cancelEditorDrag(){
 if(editorSelected>=0&&editorSelected<3)if(auto row=editorRow()){row->items[1+editorSelected].v=editorInitial;configurationDirty=true;}
 editorSelected=-1;editorRegions.clear();
}
bool editorTouch(int action,float x,float y,float dx,float dy){
 if(action==0){
  editorSelected=-1;
  float closest=FLT_MAX;
  for(auto it=editorRegions.rbegin();it!=editorRegions.rend();++it)
   if(x>=it->x&&x<=it->x+it->w&&y>=it->y&&y<=it->y+it->h){
    float distance=(x-it->x-it->w*.5f)*(x-it->x-it->w*.5f)+(y-it->y-it->h*.5f)*(y-it->y-it->h*.5f);
    if(distance<closest){closest=distance;editorSelected=it->action;}
   }
  if(editorSelected>=0){
   editorDragFrame=PositionEditor::snapshot();
   editorWidth=ImGui::GetIO().DisplaySize.x;editorHeight=ImGui::GetIO().DisplaySize.y;
   if(editorSelected<3)if(auto row=editorRow())editorInitial=row->items[1+editorSelected].v;
  }
 }
 if(editorSelected<0)return false;
 if(action==1&&editorSelected<3){
  auto current=PositionEditor::placement();
  if(current.world!=editorDragFrame.placement.world||current.scene!=editorDragFrame.placement.scene){cancelEditorDrag();return true;}
  float delta=PositionEditor::drag(dx,dy,editorDragFrame.center,editorDragFrame.axes[editorSelected],editorWidth,editorHeight);
  if(auto row=editorRow()){row->items[1+editorSelected].v=clamp(editorInitial+delta,-10000.f,10000.f);configurationDirty=true;}
 }else if(action==2){
  if(editorSelected==3)GameFeatures::command(GameFeatures::Spawn,GameFeatures::EditorReset);
  if(editorSelected==4){layoutPickerStatus.clear();GameFeatures::command(GameFeatures::Spawn,GameFeatures::EditorGenerate);message("Generation queued");}
  editorSelected=-1;configurationDirty=true;saveConfiguration();
 }else if(action==3)cancelEditorDrag();
 return true;
}
void drawPositionEditor(){
 editorRegions.clear();
 auto row=editorRow();if(!row||!row->on||row->items.size()<9||!row->items[7].v)return;
 auto frame=PositionEditor::snapshot();auto display=ImGui::GetIO().DisplaySize;
 float density=clamp(screenDensity,.5f,6.f),fontSize=11*density;
 auto draw=ImGui::GetForegroundDrawList();
 auto text=[&](ImVec2 at,const S& value,ImU32 color){draw->AddText(google,fontSize,at,color,value.c_str());};
 auto white=IM_COL32(235,240,250,245);
 if(frame.enabled&&PositionEditor::now()-frame.time<.5){
  for(auto p:frame.points)draw->AddCircleFilled(V(p.x*display.x,p.y*display.y),1.7f*density,IM_COL32(190,150,255,180));
  if(frame.ready){
   ImU32 colors[]={IM_COL32(255,85,85,255),IM_COL32(90,235,125,255),IM_COL32(85,150,255,255)};
   const char* names[]={"X","Y","Z"};auto center=V(frame.center.x*display.x,frame.center.y*display.y);
   draw->AddCircle(center,5*density,white,16,1.5f*density);
   for(int i=0;i<3;++i)if(frame.axisVisible[i]){
    auto endpoint=V(frame.axes[i].x*display.x,frame.axes[i].y*display.y);
    draw->AddLine(center,endpoint,colors[i],2*density);draw->AddCircleFilled(endpoint,6*density,colors[i]);
    text(V(endpoint.x+8*density,endpoint.y-6*density),names[i],colors[i]);
    if(!menu)editorRegions.push_back({endpoint.x-18*density,endpoint.y-18*density,36*density,36*density,i});
   }
  }
 }
 float width=min(display.x-12*density,310*density),height=57*density;
 float x=(display.x-width)*.5f,y=display.y-height-12*density;
 draw->AddRectFilled(V(x,y),V(x+width,y+height),IM_COL32(23,26,34,235),7*density);
 S status="3D editor: waiting for camera / player";
 if(frame.enabled&&PositionEditor::now()-frame.time<.5){
  auto p=PositionEditor::place({},frame.placement);char value[160];
  snprintf(value,sizeof value,"X %.2f  Y %.2f  Z %.2f  |  %zu points",p.x,p.y,p.z,frame.points.size());status=value;
 }
 text(V(x+8*density,y+6*density),status,white);
 const char* titles[]={"Recenter","Generate"};
 for(int i=0;i<2;++i){
  float bx=x+8*density+i*(width*.5f),by=y+29*density,bw=width*.5f-16*density;
  draw->AddRectFilled(V(bx,by),V(bx+bw,by+21*density),IM_COL32(65,55,88,255),4*density);
  text(V(bx+7*density,by+4*density),titles[i],white);
  if(!menu)editorRegions.push_back({bx,by,bw,21*density,3+i});
 }
}
