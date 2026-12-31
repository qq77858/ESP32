#include "Security.h"
#include "ProvisionRecord.h"
#include <nvs.h>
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
void bootloader_random_enable(){assert(!entropy);entropy=true;}
void bootloader_random_disable(){assert(entropy);entropy=false;}
void esp_fill_random(void*b,std::size_t n){assert(entropy);std::memset(b,++randomCalls,n);}
std::string rid(int i){std::ostringstream out;out<<std::hex<<std::setfill('0')<<std::setw(32)<<i;return out.str();}
void init(){flash.clear();handles.clear();staged.clear();modes.clear();nextHandle=1;commits=0;writesRadar=0;failCommit=failSet=failReadback=lastCommit=entropy=false;randomCalls=0;}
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
#endif
}
