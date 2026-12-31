#pragma once
#include "Arduino.h"
#include <functional>
#include <vector>
#include <map>
#include <utility>
#include <stdexcept>
enum HTTPMethod{HTTP_GET,HTTP_POST};
class WebServer {
public:
  using H=std::function<void()>;
  std::map<std::pair<std::string,int>,H> routes;
  std::vector<std::pair<String,String>> input;
  std::vector<std::pair<std::string,std::string>> sentHeaders;
  int status=0;String body;std::string mime;H missing;int sends=0;
  void on(const char* path,HTTPMethod method,H h){if(!routes.emplace(std::make_pair(std::string(path),int(method)),h).second)throw std::runtime_error("duplicate route");}
  void onNotFound(H h){missing=h;}
  int args(){return input.size();}
  String argName(int i){return input.at(i).first;}
  String arg(int i){return input.at(i).second;}
  void sendHeader(const char* key,const char* value){sentHeaders.emplace_back(key,value);}
  void send(int code,const char* type,String data){status=code;mime=type;body=data;++sends;}
  void send_P(int code,const char* type,const char* data){send(code,type,data);}
  void call(const char* path,HTTPMethod method,std::vector<std::pair<String,String>> params={}){
    status=0;sends=0;body=String();sentHeaders.clear();input=params;
    auto it=routes.find({path,method});if(it==routes.end()){if(missing)missing();}else it->second();
  }
};
