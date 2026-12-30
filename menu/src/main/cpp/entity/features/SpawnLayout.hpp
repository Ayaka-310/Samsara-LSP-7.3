#pragma once
#include <string>
#include <vector>
#include <cmath>
#include <cstdlib>
#include <cstdint>
#include <set>
namespace SpawnLayout {
struct Point {float x=0,y=0,z=0;};
struct Layout {uint32_t id=0;std::vector<Point> points;};
class Parser {
 const std::string& source;size_t at=0;
 void space(){while(at<source.size()&&(source[at]==' '||source[at]=='\n'||source[at]=='\r'||source[at]=='\t'))++at;}
 bool take(char c){space();if(at>=source.size()||source[at]!=c)return false;++at;return true;}
 bool key(std::string& out){
  if(!take('"'))return false;out.clear();
  while(at<source.size()&&source[at]!='"'){
   unsigned char c=source[at++];if(c<32||c=='\\'||out.size()>32)return false;out+=char(c);
  }return take('"')&&take(':');
 }
 bool number(double& value){
  space();size_t start=at;
  if(at<source.size()&&source[at]=='-')++at;
  if(at>=source.size())return false;
  if(source[at]=='0')++at;
  else {if(source[at]<'1'||source[at]>'9')return false;while(at<source.size()&&source[at]>='0'&&source[at]<='9')++at;}
  if(at<source.size()&&source[at]=='.'){++at;size_t digits=at;while(at<source.size()&&source[at]>='0'&&source[at]<='9')++at;if(at==digits)return false;}
  if(at<source.size()&&(source[at]=='e'||source[at]=='E')){
   ++at;if(at<source.size()&&(source[at]=='+'||source[at]=='-'))++at;
   size_t digits=at;while(at<source.size()&&source[at]>='0'&&source[at]<='9')++at;if(at==digits)return false;
  }
  if(at-start>64)return false;auto token=source.substr(start,at-start);char* end=nullptr;value=std::strtod(token.c_str(),&end);
  return end==token.c_str()+token.size()&&std::isfinite(value);
 }
 bool point(Point& p){
  if(!take('{'))return false;std::set<std::string> keys;
  for(int i=0;i<3;++i){
   std::string name;double value;if(!key(name)||!keys.insert(name).second||!number(value)||std::fabs(value)>10000)return false;
   if(name=="x")p.x=float(value);else if(name=="y")p.y=float(value);else if(name=="z")p.z=float(value);else return false;
   if(i<2&&!take(','))return false;
  }return take('}');
 }
 bool points(std::vector<Point>& result){
  if(!take('['))return false;
  do {Point p;if(!point(p))return false;result.push_back(p);}while(take(','));
  return take(']');
 }
public:
 explicit Parser(const std::string& text):source(text){}
 bool parse(Layout& layout){
  Layout result;if(!take('{'))return false;std::set<std::string> keys;
  for(int i=0;i<2;++i){
   std::string name;if(!key(name)||!keys.insert(name).second)return false;
   if(name=="configid"){double id;if(!number(id)||id<1||id>UINT32_MAX||std::floor(id)!=id)return false;result.id=uint32_t(id);}
   else if(name=="entities"){if(!points(result.points))return false;}else return false;
   if(i==0&&!take(','))return false;
  }
  if(!take('}'))return false;space();if(at!=source.size()||!result.id||result.points.empty())return false;
  layout=std::move(result);return true;
 }
};
inline bool parse(const std::string& text,Layout& result){return Parser(text).parse(result);}
}
