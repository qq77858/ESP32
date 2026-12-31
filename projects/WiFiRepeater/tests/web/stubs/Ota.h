#pragma once
#include "Security.h"
namespace wr {
class Ota {
public:
  bool uploading=false;int registration=0;
  bool busy()const{return uploading;}
  void registerRoutes(WebServer&,Security&){++registration;}
};
}
