#pragma once
#include "WebServer.h"
namespace wr {
enum class PasswordChangeResult{OK,INVALID,AUTH_FAILED,STORAGE,NOT_READY};
class Security {
public:
  bool auth=true,csrf=true;int authCalls=0,mutations=0,passwordChanges=0;
  PasswordChangeResult passwordResult=PasswordChangeResult::OK;
  bool require(WebServer& s,bool mutation=false){
    ++authCalls;if(mutation)++mutations;
    if(!auth){s.send(401,"application/json","{\"ok\":false}");return false;}
    if(mutation&&!csrf){s.send(403,"application/json","{\"ok\":false}");return false;}
    return true;
  }
  PasswordChangeResult changePassword(const String&,const String&){++passwordChanges;return passwordResult;}
  String csrfToken(){return String("token\"\\\n");}
};
}
