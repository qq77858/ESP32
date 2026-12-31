#include "Security.h"
#include "ProvisionRecord.h"
#include <nvs.h>
#include <esp_wifi.h>
#include <cassert>
#include <cstring>
#include <map>
#include <string>
#include <iostream>
#include <iomanip>
#include <sstream>
#include <vector>
using namespace wr;
using namespace wr::provisioning;
using Kv=std::map<std::string,std::string>;
std::map<std::string,Kv> flash;
std::map<int,std::string> handles;
std::map<int,Kv> staged;
std::map<int,nvs_open_mode_t> modes;
int nextHandle=1, commits=0, writesRadar=0;
bool failCommit=false, failSet=false, failReadback=false, lastCommit=false, entropy=false;
int randomCalls=0;
bool rfActive=false, repeatRng=false;
esp_err_t esp_wifi_get_mode(wifi_mode_t* mode){*mode=rfActive?WIFI_MODE_APSTA:WIFI_MODE_NULL;return ESP_OK;}
esp_err_t esp_wifi_get_channel(uint8_t* chan,wifi_second_chan_t* sec){if(!rfActive)return ESP_FAIL;*chan=6;*sec=WIFI_SECOND_CHAN_NONE;return ESP_OK;}
esp_err_t nvs_open(const char*n,nvs_open_mode_t mode,nvs_handle_t*h){
  if(mode==NVS_READONLY && !flash.count(n))return ESP_ERR_NVS_NOT_FOUND;
  if(mode==NVS_READWRITE)flash[n];
  *h=nextHandle++;handles[*h]=n;modes[*h]=mode;return ESP_OK;
}
void nvs_close(nvs_handle_t h){handles.erase(h);modes.erase(h);staged.erase(h);}
esp_err_t nvs_get_str(nvs_handle_t h,const char*k,char* out,std::size_t* len){
  auto& ns=flash.at(handles.at(h));auto it=ns.find(k);if(it==ns.end())return ESP_ERR_NVS_NOT_FOUND;
  if(lastCommit&&failReadback&&std::string(k)=="admin_v2")return ESP_FAIL;
  size_t n=it->second.size()+1;if(*len<n){*len=n;return ESP_ERR_NVS_INVALID_LENGTH;}
  std::memcpy(out,it->second.c_str(),n);*len=n;return ESP_OK;
}
esp_err_t nvs_set_str(nvs_handle_t h,const char*k,const char* v){
  if(handles.at(h)=="radar")++writesRadar;
  assert(modes.at(h)==NVS_READWRITE);
  if(failSet)return ESP_FAIL;
  staged[h][k]=v;return ESP_OK;
}
esp_err_t nvs_commit(nvs_handle_t h){
  if(failCommit)return ESP_FAIL;
  for(const auto& kv:staged[h])flash[handles.at(h)][kv.first]=kv.second;
  staged[h].clear();lastCommit=true;++commits;return ESP_OK;
}
void bootloader_random_enable(){assert(!entropy&&!rfActive);entropy=true;}
void bootloader_random_disable(){assert(entropy&&!rfActive);entropy=false;}
void esp_fill_random(void*b,std::size_t n){assert(entropy!=rfActive);if(!repeatRng)++randomCalls;std::memset(b,randomCalls,n);}
std::string rid(int i){std::ostringstream out;out<<std::hex<<std::setfill('0')<<std::setw(32)<<i;return out.str();}
void init(){flash.clear();handles.clear();staged.clear();modes.clear();nextHandle=1;commits=0;writesRadar=0;failCommit=failSet=failReadback=lastCommit=entropy=false;randomCalls=0;rfActive=repeatRng=false;}
void putRecord(const Record& r){std::string val;assert(encode(r,val));flash["wr-sec"]["admin_v2"]=val;}
Record getRecord(){Record r;assert(decode(flash["wr-sec"]["admin_v2"],r));return r;}
void requireAuth(Security& s,const char* pwd) {
  WebServer web;web.authorization=String("Basic test");
  web.expectedPassword=String(pwd);
  assert(s.authorized(web));
  assert(!s.require(web,true));assert(web.status==403);
  web.csrf=s.csrfToken();assert(s.require(web,true));
}
int main(){
#if defined(WR_INITIAL_ADMIN_PASSWORD) && defined(WR_PROVISION_ID)
  const std::string password=WR_INITIAL_ADMIN_PASSWORD,receipt=WR_PROVISION_ID;
  // Private provisioning with original legacy state preserved.
  init();flash["radar"]["admin"]="1111222233334444";
  Security s;assert(s.begin()&&s.newlyProvisioned());assert(s.setupPassword().equalsConstantTime(String(password.c_str())));requireAuth(s,password.c_str());
  assert(flash["radar"]["admin"]=="1111222233334444"&&writesRadar==0&&commits==1);
  auto r=getRecord();assert(r.password==password&&r.receipts.size()==1&&r.receipts[0]==receipt);
  // Later password survives reapplying already-consumed personal image.
  assert(replacePassword(r,"fixture-later"));putRecord(r);
  Security replay;assert(replay.begin()&&!replay.newlyProvisioned());
  assert(replay.setupPassword().equalsConstantTime(String("fixture-later")));requireAuth(replay,"fixture-later");assert(commits==1);
  // Failed commit may not publish credential or authorize users; retry once durable.
  init();failCommit=true;Security noCommit;assert(!noCommit.begin()&&noCommit.setupPassword().length()==0);
  assert(!flash["wr-sec"].count("admin_v2"));failCommit=false;Security retry;assert(retry.begin()&&getRecord().receipts.size()==1);
  init();failSet=true;Security noSet;assert(!noSet.begin()&&noSet.setupPassword().length()==0);
  init();failReadback=true;Security badReadback;assert(!badReadback.begin()&&badReadback.setupPassword().length()==0);
  init();flash["wr-sec"]["admin_v2"]="corrupt";Security malformed;assert(!malformed.begin()&&commits==0);
  init();Record full;full.password="fixture-old";for(int i=100;i<100+int(MAX_RECEIPTS);++i)full.receipts.push_back(rid(i));putRecord(full);Security limit;assert(!limit.begin()&&commits==0&&getRecord().password=="fixture-old");
  std::cout<<"PASS: private fixture provisioning / commit-readback failure / old-image replay / receipt-full / corrupt record / legacy read-only\n";
  // RC3: real password-change API with current test credential; prior consumed receipt stays.
  init();flash["radar"]["admin"]="1111222233334444";flash["wr-net-v1"]["cfg"]="fixture-ap-config";
  Security active;assert(active.begin());rfActive=true;
  const String initialToken=active.csrfToken();
  assert(active.changePassword(String("wrong-fixture"),String("fixture-next"))==PasswordChangeResult::AUTH_FAILED);
  assert(active.changePassword(String(password.c_str()),String("short"))==PasswordChangeResult::INVALID);
  assert(active.changePassword(String(password.c_str()),String(password.c_str()))==PasswordChangeResult::INVALID);
  repeatRng=true;
  assert(active.changePassword(String(password.c_str()),String("fixture-next"))==PasswordChangeResult::NOT_READY);repeatRng=false;
  assert(active.changePassword(String(password.c_str()),String("fixture-next"))==PasswordChangeResult::OK);
  assert(active.ready()&&!active.csrfToken().equalsConstantTime(initialToken));
  requireAuth(active,"fixture-next");
  WebServer old;old.authorization=String("Basic test");old.expectedPassword=String(password.c_str());old.csrf=initialToken;
  assert(!active.authorized(old));old.expectedPassword=String("fixture-next");assert(active.authorized(old));assert(!active.tokenValid(old));
  assert(flash["wr-net-v1"]["cfg"]=="fixture-ap-config"&&flash["radar"]["admin"]=="1111222233334444"&&writesRadar==0);
  assert(getRecord().password=="fixture-next"&&getRecord().receipts.size()==1&&getRecord().receipts[0]==receipt);
  rfActive=false;Security coldReplay;assert(coldReplay.begin()&&!coldReplay.newlyProvisioned());requireAuth(coldReplay,"fixture-next");
  rfActive=true;failCommit=true;
  assert(coldReplay.changePassword(String("fixture-next"),String("fixture-third"))==PasswordChangeResult::STORAGE);
  assert(!coldReplay.ready()&&coldReplay.csrfToken().length()==0&&!coldReplay.authorized(old));
  failCommit=false;rfActive=false;Security afterFail;assert(afterFail.begin());requireAuth(afterFail,"fixture-next");
  std::cout<<"PASS: private change preserves receipts and AP/legacy state; old auth/token revoked; repeated RNG and failed commit rejected; same personalized image retains new password\n";
#else
  // Generic newer image must retain persisted personalized record over legacy.
  init();Record kept;kept.password="fixture-personal";kept.receipts.push_back(rid(1));putRecord(kept);
  flash["radar"]["admin"]="1111222233334444";flash["wr-sec"]["admin"]=std::string(32,'a');
  Security generic;assert(generic.begin()&&!generic.newlyProvisioned());assert(generic.setupPassword().equalsConstantTime(String("fixture-personal")));requireAuth(generic,"fixture-personal");assert(commits==0&&writesRadar==0);
  // Prior generic behavior if no custom record.
  init();flash["radar"]["admin"]="1111222233334444";Security legacy;assert(legacy.begin());requireAuth(legacy,"1111222233334444");assert(commits==0&&writesRadar==0);
  init();flash["wr-sec"]["admin"]=std::string(32,'a');Security rc1;assert(rc1.begin());requireAuth(rc1,std::string(32,'a').c_str());assert(commits==0);
  init();Security fresh;assert(fresh.begin()&&fresh.newlyProvisioned());assert(randomCalls==2&&commits==1&&flash["wr-sec"]["admin"].size()==32);
  auto pw=flash["wr-sec"]["admin"];Security cold;assert(cold.begin()&&!cold.newlyProvisioned());requireAuth(cold,pw.c_str());assert(commits==1);
  init();flash["wr-sec"]["admin_v2"]="corrupt";flash["radar"]["admin"]="1111222233334444";Security malformed;assert(!malformed.begin()&&commits==0);
  init();failCommit=true;Security storage;assert(!storage.begin()&&storage.setupPassword().length()==0);
  std::cout<<"PASS: generic record precedence / legacy compatibility / RC1 random recovery / cold reboot / corrupt and commit-failure fail-closed\n";
  // Generic RC3 legacy-to-v2 migration, no receipts yet, RF-active random.
  init();flash["radar"]["admin"]="1111222233334444";flash["wr-net-v1"]["cfg"]="fixture-ap-config";
  Security active;assert(active.begin());auto oldToken=active.csrfToken();
  assert(active.changePassword(String("1111222233334444"),String("fixture-next"))==PasswordChangeResult::NOT_READY); // RF inactive
  assert(active.ready()&&active.csrfToken().equalsConstantTime(oldToken)&&commits==0);
  rfActive=true;assert(active.changePassword(String("wrong-fixture"),String("fixture-next"))==PasswordChangeResult::AUTH_FAILED);
  assert(active.changePassword(String("1111222233334444"),String("fixture-next"))==PasswordChangeResult::OK);
  assert(active.ready()&&getRecord().password=="fixture-next"&&getRecord().receipts.empty());
  assert(flash["wr-net-v1"]["cfg"]=="fixture-ap-config"&&flash["radar"]["admin"]=="1111222233334444"&&writesRadar==0);
  assert(!active.csrfToken().equalsConstantTime(oldToken));requireAuth(active,"fixture-next");
  WebServer old;old.authorization=String("Basic test");old.expectedPassword=String("1111222233334444");old.csrf=oldToken;
  assert(!active.authorized(old));old.expectedPassword=String("fixture-next");assert(active.authorized(old));assert(!active.tokenValid(old));
  rfActive=false;Security changedCold;assert(changedCold.begin());requireAuth(changedCold,"fixture-next");
  // Readback uncertainty after durable success: old and current auth fail closed
  // until restart, where the actual committed record decides.
  rfActive=true;failReadback=true;lastCommit=false;
  assert(changedCold.changePassword(String("fixture-next"),String("fixture-third"))==PasswordChangeResult::STORAGE);
  assert(!changedCold.ready()&&changedCold.csrfToken().length()==0&&!changedCold.authorized(old));
  failReadback=false;rfActive=false;Security reboot;assert(reboot.begin());requireAuth(reboot,"fixture-third");
  // If a previously loaded record disappears, do not overwrite it as fresh.
  rfActive=true;flash["wr-sec"].erase("admin_v2");
  assert(reboot.changePassword(String("fixture-third"),String("fixture-fourth"))==PasswordChangeResult::STORAGE);
  assert(!reboot.ready()&&flash["wr-sec"].count("admin_v2")==0);
  std::cout<<"PASS: generic password-change migration, RF requirement, exact token/auth revocation, unchanged AP/legacy state, committed-readback uncertainty and lost-record fail closed\n";
#endif
}
