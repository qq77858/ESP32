#include "WebUi.h"
#include "WrNetwork.h"
#include "Security.h"
#include "Ota.h"
#include <cassert>
#include <iostream>
using namespace wr;
int main(){
 WebServer s;Network n;Security sec;Ota ota;
 registerWebRoutes(s,n,sec,ota);
 assert(ota.registration==1);
 assert(s.routes.size()==9);
 sec.auth=false;
 s.call("/",HTTP_GET);assert(s.status==401&&s.sends==1);
 s.call("/api/status",HTTP_GET);assert(s.status==401);
 s.call("/api/session",HTTP_GET);assert(s.status==401);
 s.call("/api/clients",HTTP_GET);assert(s.status==401&&n.clientsQueries==0);
 s.call("/api/scan",HTTP_GET);assert(s.status==401&&n.scans==0);
 s.call("/api/profiles",HTTP_POST,{{"ssid","A"},{"password","12345678"}});assert(s.status==401&&n.saves==0);
 s.call("/api/ap",HTTP_POST);assert(s.status==401&&n.apChanges==0);
 sec.auth=true;
 s.call("/",HTTP_GET);assert(s.status==200&&s.mime.find("text/html")==0);
 bool csp=false,noCache=false;for(const auto& h:s.sentHeaders){if(h.first=="Content-Security-Policy")csp=true;if(h.first=="Cache-Control")noCache=true;}
 assert(csp&&noCache);
 s.call("/api/session",HTTP_GET);assert(s.status==200&&s.body.str().find("token\\\"\\\\\\u000a")!=std::string::npos);
 s.call("/api/status",HTTP_GET);assert(s.status==200&&s.body.str()=="{\"lan\":true}");
 sec.csrf=false;
 s.call("/api/clients",HTTP_GET);assert(s.status==200&&n.clientsQueries==1&&s.body.str().find("12:34:56:78:9a:bc")!=std::string::npos);
 s.call("/api/scan",HTTP_GET);assert(s.status==403&&n.scans==0);
 s.call("/api/profiles",HTTP_POST,{{"ssid","A"},{"password","12345678"}});assert(s.status==403&&n.saves==0);
 s.call("/api/profiles/remove",HTTP_POST,{{"ssid","A"}});assert(s.status==403&&n.removes==0);
 s.call("/api/ap",HTTP_POST,{{"ssid","R"},{"password","12345678"}});assert(s.status==403&&n.apChanges==0);
 sec.csrf=true;ota.uploading=true;
 s.call("/api/scan",HTTP_GET);assert(s.status==409&&n.scans==0);
 s.call("/api/ap",HTTP_POST,{{"ssid","R"},{"password","12345678"}});assert(s.status==409&&n.apChanges==0);
 ota.uploading=false;s.call("/api/scan",HTTP_GET);assert(s.status==200&&n.scans==1);
 s.call("/api/profiles",HTTP_POST,{{"ssid","A"},{"password","12345678"}});assert(s.status==200&&n.saves==1);
 assert(s.body.str()=="{\"ok\":true}");
 s.call("/api/profiles",HTTP_POST,{{"ssid","Open"},{"password",""}});assert(s.status==200&&n.saves==2);
 s.call("/api/profiles",HTTP_POST,{{"ssid","A"},{"password","short"}});assert(s.status==400&&n.saves==2);
 s.call("/api/profiles",HTTP_POST,{{"ssid","A"},{"ssid","B"}});assert(s.status==400&&n.saves==2);
 s.call("/api/profiles",HTTP_POST,{{"ssid",String(std::string(33,'x'))},{"password","12345678"}});assert(s.status==400&&n.saves==2);
 s.call("/api/profiles",HTTP_POST,{{"ssid","AB\n"},{"password","12345678"}});assert(s.status==400&&n.saves==2);
 s.call("/api/ap",HTTP_POST,{{"ssid","R"},{"password",""}});assert(s.status==400&&n.apChanges==0);
 s.call("/api/ap",HTTP_POST,{{"ssid","R"},{"password","12345678"}});assert(s.status==200&&n.apChanges==1);
 s.call("/api/profiles/remove",HTTP_POST,{{"ssid","A"}});assert(s.status==200&&n.removes==1);
 n.result=false;s.call("/api/profiles",HTTP_POST,{{"ssid","A"},{"password","12345678"}});assert(s.status==409&&n.saves==3);
 s.call("/missing",HTTP_GET);assert(s.status==404&&s.sends==1);
 sec.auth=false;s.call("/missing",HTTP_GET);assert(s.status==401);
 std::cout<<"PASS web route host checks: auth/CSRF, authenticated clients read, OTA gate, validation, JSON escapes, secure headers, 404\n";
}
