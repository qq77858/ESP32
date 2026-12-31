#pragma once
#include "WebServer.h"
namespace wr {
class Security {
public:
  bool auth=true,csrf=true;int authCalls=0,mutations=0;
  bool require(WebServer& s,bool mutation=false){
    ++authCalls;if(mutation)++mutations;
    if(!auth){s.send(401,"application/json","{\"ok\":false}");return false;}
    if(mutation&&!csrf){s.send(403,"application/json","{\"ok\":false}");return false;}
    return true;
  }
  String csrfToken(){return String("token\"\\\n");}
};
}
