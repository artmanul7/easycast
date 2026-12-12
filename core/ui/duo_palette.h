// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "json.hpp"
#include <fstream>
#include <array>
namespace duo {
using Palette=std::array<unsigned,11>;
static const Palette dark={0x1c1b22,0x49444d,0x1a1921,0x39353d,0x0e0e13,0xe7e0d4,0xf4f0e7,0xf5b828,0x17171c,0x09090e,0x10151a};
static const Palette light={0xeeeae0,0xdedacc,0xfffcf6,0xffffff,0xdfdace,0x504d57,0x201e27,0xd28a00,0x17171c,0xcac6bd,0x10151a};
static unsigned color(const std::string &v,unsigned fallback) {
 if(v.size()==7 && v[0]=='#' && v.find_first_not_of("0123456789abcdefABCDEF",1)==std::string::npos)
  return (unsigned)strtoul(v.c_str()+1,nullptr,16);
 static const std::pair<const char*,unsigned> colors[]={{"yellow",0xf5b828},{"red",0xf05255},{"orange",0xff9135},{"blue",0x559bff},{"green",0x4ac582},{"purple",0xab86ef},{"pink",0xf078ad},{"cyan",0x3cc6e8},{"teal",0x39c5bd}};
 for(auto &c:colors) if(v==c.first)return c.second;
 return fallback;
}
static Palette palette(int mode) {
 if(mode)return mode==2?light:dark;
 const char* dir=getenv("EASYCAST_BANANA_DATA");
 std::string root=dir?dir:"/data/banana", theme,accent,line;
 std::ifstream in(root+"/settings.conf");
 while(std::getline(in,line)){
  line.erase(std::remove_if(line.begin(),line.end(),[](unsigned char c){return isspace(c);}),line.end());
  if(line.find("theme=")==0)theme=line.substr(6);
  if(line.find("accent=")==0)accent=line.substr(7);
 }
 Palette p=theme=="light"?light:dark;
 p[7]=color(accent,p[7]);
 if(theme.find("user:")!=0 || theme.find_first_of("/\\")!=std::string::npos)return p;
 std::string name=theme.substr(5)+".json";
 std::ifstream file(root+"/themes/"+name);
 if(!file)file.open("/usr/share/banana/themes/"+name);
 if(!file)return dark;
 try {
  auto j=nlohmann::json::parse(file,nullptr,false,true);
  if(!j.is_object())return dark;
  p=j.value("base","dark")=="light"?light:dark;
  p[7]=color(accent,p[7]);
  auto a=j["accent"];
  if(a.is_object())a=a.value("base","");
  if(a.is_string())p[7]=color(a.get<std::string>(),p[7]);
  if(j["accents"].is_object())p[7]=color(j["accents"].value(accent,""),p[7]);
  const char* keys[]={"screenBg","screenBand","panelBody","panelBand","panelLow","edge","ink"};
  if(j["colors"].is_object())for(int i=0;i<7;i++)p[i]=color(j["colors"].value(keys[i],""),p[i]);
 }catch(...){return dark;}
 return p;
}
}
