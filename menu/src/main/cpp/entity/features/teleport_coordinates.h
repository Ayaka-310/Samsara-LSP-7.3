#include "game_storage_paths.h"
#pragma once
#include <cmath>
#include <cctype>
#include <string>
#include <sstream>
#include <algorithm>
#include <fstream>
#include <vector>
#include <sys/stat.h>
namespace TeleportCoordinates {
inline const char* directory=GameStoragePaths::esp("");
inline constexpr char defaultFilename[]="coordinates.txt";
struct Position{float x=0,y=0,z=0;};
inline bool valid(Position p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z)&&std::fabs(p.x)<=1e6f&&std::fabs(p.y)<=1e6f&&std::fabs(p.z)<=1e6f;}
inline bool parse(std::string line,Position&out){
 if(line.size()>=3&&line.compare(0,3,"\xef\xbb\xbf")==0)line.erase(0,3);
 auto first=line.find_first_not_of(" \t\r\n"),last=line.find_last_not_of(" \t\r\n");if(first==std::string::npos)return false;line=line.substr(first,last-first+1);
 auto tag=line.find(" @");if(tag!=std::string::npos){if(line.substr(tag)!=" @WanMiankernel")return false;line.resize(tag);}
 if(std::count(line.begin(),line.end(),',')!=2)return false;std::replace(line.begin(),line.end(),',',' ');
 Position value;char extra;std::istringstream input(line);if(!(input>>value.x>>value.y>>value.z)||(input>>extra)||!valid(value))return false;out=value;return true;
}
inline bool appendPlain(const std::string& line,std::vector<Position>& out){
 Position point;
 if(!parse(line,point))return false;
 out.push_back(point);return true;
}
inline bool taggedId(const std::string& field){
 return field.size()==8&&std::all_of(field.begin(),field.end(),[](unsigned char c){return std::isxdigit(c);});
}
inline bool appendTagged(const std::string& line,std::vector<Position>& out){
 if(appendPlain(line,out))return true;
 std::vector<std::string> fields;
 for(size_t start=line.compare(0,3,"\xef\xbb\xbf")==0?3:0;;){
  const auto end=line.find(',',start);
  auto field=line.substr(start,end-start);
  const auto first=field.find_first_not_of(" \t\r"),last=field.find_last_not_of(" \t\r");
  fields.push_back(first==std::string::npos?std::string{}:field.substr(first,last-first+1));
  if(end==std::string::npos)break;
  start=end+1;
 }
 auto number=[](const std::string& field,float& value){
  std::istringstream input(field);char extra;
  return bool(input>>value)&&!(input>>extra);
 };
 for(size_t i=0;i<fields.size();){
  Position point;
  if(fields.size()-i<4||!taggedId(fields[i])||
     !number(fields[i+1],point.x)||!number(fields[i+2],point.y)||!number(fields[i+3],point.z)||!valid(point))return false;
  out.push_back(point);i+=4;
  // A second record can start in the omitted label's position.
  if(i<fields.size()&&(fields.size()-i<4||!taggedId(fields[i])))++i;
 }
 return true;
}
enum class LoadError{None,Unreadable,TooLarge,InvalidLine};
struct LoadResult{LoadError error;size_t line=0;};
using AppendLine=bool(*)(const std::string&,std::vector<Position>&);
inline LoadResult read(std::istream& input,std::vector<Position>& out,AppendLine append=appendPlain){
 std::vector<Position> next;
 std::string line;size_t bytes=0,lineNumber=0;
 while(std::getline(input,line)){
  ++lineNumber;bytes+=line.size()+1;
  if(bytes>262144||line.size()>512)return {LoadError::TooLarge};
  if(line.find_first_not_of(" \t\r")==std::string::npos)continue;
  if(next.size()>=4096)return {LoadError::TooLarge};
  if(!append(line,next))return {LoadError::InvalidLine,lineNumber};
  if(next.size()>4096)return {LoadError::TooLarge};
 }
 if(input.bad()||!input.eof()||next.empty())return {LoadError::Unreadable};
 out.swap(next);
 return {LoadError::None};
}
inline LoadResult loadFile(const char* path,std::vector<Position>& out,AppendLine append=appendPlain){
 struct stat info{};
 if(stat(path,&info)||!S_ISREG(info.st_mode))return {LoadError::Unreadable};
 if(info.st_size>262144)return {LoadError::TooLarge};
 std::ifstream input(path,std::ios::binary);
 return input?read(input,out,append):LoadResult{LoadError::Unreadable};
}
}
