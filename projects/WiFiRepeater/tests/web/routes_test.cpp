#include "WebUi.h"
#include "WrNetwork.h"
#include "Security.h"
#include "Ota.h"
#include <cassert>
#include <iostream>
#include <zlib.h>
#include "WebEncoding.h"
#include "WebPageGzip.h"
using namespace wr;
bool hostInflaterFail=false;
static bool headerIs(const WebServer& s,const std::string& key,const std::string& value){
    for(const auto& h:s.sentHeaders){if(h.first==key&&h.second==value)return true;}
    return false;
}
static std::string ungzip(const std::string& data){
    z_stream z{};
    assert(inflateInit2(&z,31)==Z_OK);
    z.next_in=reinterpret_cast<Bytef*>(const_cast<char*>(data.data()));z.avail_in=data.size();
    std::string expanded(WEB_PAGE_HTML_SIZE,'\0');
    z.next_out=reinterpret_cast<Bytef*>(&expanded[0]);z.avail_out=expanded.size();
    assert(inflate(&z,Z_FINISH)==Z_STREAM_END);
    assert(z.total_in==data.size()&&z.total_out==expanded.size());inflateEnd(&z);return expanded;
}
int main(){
 WebServer s;Network n;Security sec;Ota ota;
 registerWebRoutes(s,n,sec,ota);
 assert(ota.registration==1);
 assert(s.routes.size()==12);
 sec.auth=false;
 s.acceptEncoding=String("gzip");
 s.call("/",HTTP_GET);assert(s.status==401&&s.sends==1&&!headerIs(s,"Content-Encoding","gzip"));s.acceptEncoding=String();
 s.call("/api/status",HTTP_GET);assert(s.status==401);
 s.call("/api/session",HTTP_GET);assert(s.status==401);
 s.call("/api/clients",HTTP_GET);assert(s.status==401&&n.clientsQueries==0);
 s.call("/api/scan",HTTP_GET);assert(s.status==401&&n.scans==0);
 s.call("/api/profiles",HTTP_POST,{{"ssid","A"},{"password","12345678"}});assert(s.status==401&&n.saves==0);
 s.call("/api/ap",HTTP_POST);assert(s.status==401&&n.apChanges==0);
 s.call("/api/tx-power",HTTP_POST,{{"dbm","20"}});assert(s.status==401&&n.powerChanges==0);
 s.call("/api/admin-password",HTTP_POST,{{"current","dummyold"},{"replacement","dummynew"}});assert(s.status==401&&sec.passwordChanges==0);
 s.call("/api/profiles/connect",HTTP_POST,{{"ssid","A"}});assert(s.status==401&&n.connects==0);
 sec.auth=true;
 s.call("/",HTTP_GET);assert(s.status==200&&s.mime.find("text/html")==0);
 assert(s.contentLength==WEB_PAGE_HTML_SIZE&&s.body.length()==WEB_PAGE_HTML_SIZE);
 assert(headerIs(s,"Vary","Accept-Encoding")&&!headerIs(s,"Content-Encoding","gzip"));
 const std::string identity=s.body.str();
 assert(identity.find("<!doctype html>")!=std::string::npos);
 s.acceptEncoding=String("gzip, deflate, br");s.call("/",HTTP_GET);
 assert(s.status==200&&s.contentLength==sizeof(WEB_PAGE_GZIP)&&s.body.length()==sizeof(WEB_PAGE_GZIP));
 assert(headerIs(s,"Content-Encoding","gzip")&&headerIs(s,"Vary","Accept-Encoding"));
 assert(ungzip(s.body.str())==identity);
 s.acceptEncoding=String("gzip;q=0, identity;q=1, *;q=0.2");s.call("/",HTTP_GET);
 assert(s.status==200&&s.body.str()==identity&&!headerIs(s,"Content-Encoding","gzip"));
 s.acceptEncoding=String("gzip;q=0, identity;q=0");s.call("/",HTTP_GET);
 assert(s.status==406&&s.body.length()==0&&headerIs(s,"Vary","Accept-Encoding")&&!headerIs(s,"Content-Encoding","gzip"));
 s.acceptEncoding=String("br, identity;q=0");s.call("/",HTTP_GET);assert(s.status==406);
 s.acceptEncoding=String("*");s.call("/",HTTP_GET);assert(s.status==200&&headerIs(s,"Content-Encoding","gzip"));
 s.acceptEncoding=String("*;q=0");s.call("/",HTTP_GET);assert(s.status==406);
 s.acceptEncoding=String("GZip;q=0.5, identity;q=0.1");s.call("/",HTTP_GET);assert(s.status==200&&headerIs(s,"Content-Encoding","gzip"));
 s.acceptEncoding=String("gzip;q=0.5, identity");s.call("/",HTTP_GET);assert(s.status==200&&s.body.str()==identity);
 s.acceptEncoding=String("xgzip, not-gzip");s.call("/",HTTP_GET);assert(s.status==200&&s.body.str()==identity);
 s.acceptEncoding=String("gzip;q=0, gzip");s.call("/",HTTP_GET);assert(s.status==200&&s.body.str()==identity);
 s.acceptEncoding=String("gzip;q=invalid");s.call("/",HTTP_GET);assert(s.status==200&&s.body.str()==identity);
 s.acceptEncoding=String();
 hostInflaterFail=true;s.call("/",HTTP_GET);assert(s.status==500&&!headerIs(s,"Content-Encoding","gzip"));hostInflaterFail=false;
 s.call("/",HTTP_GET);assert(s.status==200&&s.body.str()==identity);
 // Restore a successful page response for the existing header checks.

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
 s.call("/api/tx-power",HTTP_POST,{{"dbm","20"}});assert(s.status==403&&n.powerChanges==0);
 s.call("/api/admin-password",HTTP_POST,{{"current","dummyold"},{"replacement","dummynew"}});assert(s.status==403&&sec.passwordChanges==0);
 s.call("/api/profiles/connect",HTTP_POST,{{"ssid","A"}});assert(s.status==403&&n.connects==0);
 sec.csrf=true;ota.uploading=true;
 s.call("/api/scan",HTTP_GET);assert(s.status==409&&n.scans==0);
 s.call("/api/ap",HTTP_POST,{{"ssid","R"},{"password","12345678"}});assert(s.status==409&&n.apChanges==0);
 s.call("/api/tx-power",HTTP_POST,{{"dbm","20"}});assert(s.status==409&&n.powerChanges==0);
 s.call("/api/admin-password",HTTP_POST,{{"current","dummyold"},{"replacement","dummynew"}});assert(s.status==409&&sec.passwordChanges==0);
 s.call("/api/profiles/connect",HTTP_POST,{{"ssid","A"}});assert(s.status==409&&n.connects==0);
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
 s.call("/api/profiles/connect",HTTP_POST,{{"ssid","A"}});assert(s.status==200&&n.connects==1&&n.name.str()=="A"&&n.saves==2);
 s.call("/api/profiles/connect",HTTP_GET);assert(s.status==404&&n.connects==1);
 s.call("/api/profiles/connect",HTTP_POST,{{"ssid","A"},{"password","secret123"}});assert(s.status==400&&n.connects==1);
 s.call("/api/profiles/connect",HTTP_POST,{{"ssid","A"},{"ssid","B"}});assert(s.status==400&&n.connects==1);
 s.call("/api/profiles/connect",HTTP_POST,{{"ssid",""}});assert(s.status==400&&n.connects==1);
 s.call("/api/profiles/remove",HTTP_POST,{{"ssid","A"}});assert(s.status==200&&n.removes==1);
 s.call("/api/tx-power",HTTP_POST,{{"dbm","20"}});assert(s.status==200&&n.powerChanges==1&&n.lastDbm==20);
 s.call("/api/tx-power",HTTP_POST,{{"dbm","15"}});assert(s.status==200&&n.powerChanges==2&&n.lastDbm==15);
 s.call("/api/tx-power",HTTP_POST,{{"dbm","18"}});assert(s.status==200&&n.powerChanges==3&&n.lastDbm==18);
 s.call("/api/tx-power",HTTP_POST,{{"dbm","11"}});assert(s.status==200&&n.powerChanges==4&&n.lastDbm==11);
 s.call("/api/tx-power",HTTP_POST,{{"dbm","20"},{"dbm","11"}});assert(s.status==400&&n.powerChanges==4);
 for(const char* invalid:{"", "30", "11.5", "20x", " 20", "020", "-11"}){
    s.call("/api/tx-power",HTTP_POST,{{"dbm",invalid}});assert(s.status==400&&n.powerChanges==4);
 }
 s.call("/api/tx-power",HTTP_GET,{{"dbm","20"}});assert(s.status==404&&n.powerChanges==4);
 s.call("/api/admin-password",HTTP_GET,{{"current","dummyold"},{"replacement","dummynew"}});assert(s.status==404&&sec.passwordChanges==0);
 s.call("/api/admin-password",HTTP_POST,{{"current",""},{"replacement","dummynew"}});assert(s.status==400&&sec.passwordChanges==0);
 s.call("/api/admin-password",HTTP_POST,{{"current","dummyold"},{"replacement","short"}});assert(s.status==400&&sec.passwordChanges==0);
 s.call("/api/admin-password",HTTP_POST,{{"current","dummyold"},{"replacement","dummy\\new"}});assert(s.status==400&&sec.passwordChanges==0);
 s.call("/api/admin-password",HTTP_POST,{{"current","dummyold"},{"replacement","dummy\"new"}});assert(s.status==400&&sec.passwordChanges==0);
 s.call("/api/admin-password",HTTP_POST,{{"current","dummyold"},{"current","dummynew"}});assert(s.status==400&&sec.passwordChanges==0);
 s.call("/api/admin-password",HTTP_POST,{{"current","dummyold"},{"replacement","dummynew"},{"repeat","dummynew"}});assert(s.status==400&&sec.passwordChanges==0);
 n.apStored=false;s.call("/api/admin-password",HTTP_POST,{{"current","dummyold"},{"replacement","dummynew"}});assert(s.status==503&&sec.passwordChanges==0);n.apStored=true;
 s.call("/api/admin-password",HTTP_POST,{{"current","dummyold"},{"replacement","dummynew"}});assert(s.status==200&&sec.passwordChanges==1&&s.body.str()=="{\"ok\":true}");
 auto verifyResult=[&](PasswordChangeResult result,int status){
   sec.passwordResult=result;
   s.call("/api/admin-password",HTTP_POST,{{"current","dummyold"},{"replacement","dummynew"}});
   assert(s.status==status&&s.sends==1&&s.body.str().find("dummy")==std::string::npos);
 };
 verifyResult(PasswordChangeResult::INVALID,400);
 verifyResult(PasswordChangeResult::AUTH_FAILED,403);
 verifyResult(PasswordChangeResult::STORAGE,503);
 verifyResult(PasswordChangeResult::NOT_READY,503);
 n.result=false;
 s.call("/api/profiles/connect",HTTP_POST,{{"ssid","unknown"}});assert(s.status==409&&n.connects==2&&n.saves==2);
 s.call("/api/tx-power",HTTP_POST,{{"dbm","20"}});assert(s.status==409&&n.powerChanges==5);
 s.call("/api/profiles",HTTP_POST,{{"ssid","A"},{"password","12345678"}});assert(s.status==409&&n.saves==3);
 s.call("/missing",HTTP_GET);assert(s.status==404&&s.sends==1);
 sec.auth=false;s.call("/missing",HTTP_GET);assert(s.status==401);
 std::cout<<"PASS web route host checks: auth/CSRF, gzip and identity byte-equal page, encoding q negotiation, authenticated clients read, OTA gate, Tx power range, password mutation auth and result mapping, validation, JSON escapes, secure headers, 404\n";
}
