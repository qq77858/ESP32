// Host behavioral test, no real credentials or ESP32 access.
#include "Security.h"
#include "ProvisionRecord.h"
#include "nvs.h"
#include "esp_wifi.h"
#include <cassert>
#include <cstring>
#include <iostream>
#include <map>
#include <set>
#include <string>

using namespace wr;
using R = PasswordChangeResult;
static std::map<std::string,std::string> flash,pending;
static std::map<nvs_handle_t,std::string> handles;
static std::set<std::string> namespaces;
static nvs_handle_t counter;
static bool setFails, commitFails, commitAppliedButFailed, failReadback, staleReadback;
static bool readbackTriggered, entropyEnabled, rfActive, channelFailure;
static unsigned randomCounter, earlyRandomCalls, liveRandomCalls, commits;

void clearState() {
  flash.clear(); pending.clear(); handles.clear(); namespaces.clear();
  counter=0; setFails=false; commitFails=false; commitAppliedButFailed=false;
  failReadback=false; staleReadback=false; readbackTriggered=false;
  entropyEnabled=false; rfActive=false; channelFailure=false;
  randomCounter=0; earlyRandomCalls=0; liveRandomCalls=0; commits=0;
}
static std::string key(nvs_handle_t h,const char* k){ return handles.at(h)+"/"+k; }
static void put(const std::string& ns,const std::string& k,const std::string& v) {
  namespaces.insert(ns); flash[ns+"/"+k]=v;
}
esp_err_t nvs_open(const char* name,nvs_open_mode_t mode,nvs_handle_t* h){
  if(mode==NVS_READONLY && !namespaces.count(name)) return ESP_ERR_NVS_NOT_FOUND;
  namespaces.insert(name); *h=++counter; handles[*h]=name;return ESP_OK;
}
esp_err_t nvs_get_str(nvs_handle_t h,const char*k,char* buf,std::size_t* n){
  const std::string full=key(h,k);
  if(full=="wr-sec/admin_v2" && readbackTriggered && failReadback) return ESP_FAIL;
  auto it=flash.find(full);
  if(it==flash.end())return ESP_ERR_NVS_NOT_FOUND;
  std::string value=it->second;
  if(full=="wr-sec/admin_v2" && readbackTriggered && staleReadback) value="WRSEC2||wrong-fixture";
  auto need=value.size()+1;
  if(*n<need)return ESP_ERR_NVS_INVALID_LENGTH;
  std::memcpy(buf,value.c_str(),need);*n=need;return ESP_OK;
}
esp_err_t nvs_set_str(nvs_handle_t h,const char*k,const char*v){
  if(setFails)return ESP_FAIL;
  pending[key(h,k)]=v;
  return ESP_OK;
}
esp_err_t nvs_commit(nvs_handle_t h){
  ++commits;
  if(commitFails)return ESP_FAIL;
  const std::string ns=handles.at(h)+"/";
  for(auto i=pending.begin();i!=pending.end();){
    if(i->first.compare(0,ns.size(),ns)==0){flash[i->first]=i->second;i=pending.erase(i);}
    else ++i;
  }
  if(failReadback || staleReadback) readbackTriggered=true;
  return commitAppliedButFailed ? ESP_FAIL : ESP_OK;
}
void nvs_close(nvs_handle_t h){
  const std::string ns=handles.at(h)+"/";
  for(auto i=pending.begin();i!=pending.end();) {
    if(i->first.compare(0,ns.size(),ns)==0)i=pending.erase(i);
    else ++i;
  }
  handles.erase(h);
}
void bootloader_random_enable(){ assert(!rfActive && !entropyEnabled); entropyEnabled=true; }
void bootloader_random_disable(){ assert(!rfActive && entropyEnabled); entropyEnabled=false; }
void esp_fill_random(void* p,size_t n){
  assert(entropyEnabled != rfActive);
  if(entropyEnabled)++earlyRandomCalls;
  if(rfActive)++liveRandomCalls;
  auto b=static_cast<uint8_t*>(p);
  while(n--)*b++=++randomCounter;
}
esp_err_t esp_wifi_get_mode(wifi_mode_t* mode){*mode=rfActive?WIFI_MODE_APSTA:WIFI_MODE_NULL;return ESP_OK;}
esp_err_t esp_wifi_get_channel(uint8_t* ch,wifi_second_chan_t* secondary){
  *ch=rfActive?6:0;*secondary=WIFI_SECOND_CHAN_NONE;
  return channelFailure?ESP_FAIL:ESP_OK;
}
static void assertEqual(const String& actual,const std::string& expected){assert(std::string(actual.c_str())==expected);}
static provisioning::Record record() {
  provisioning::Record r;
  assert(provisioning::decode(flash.at("wr-sec/admin_v2"),r));
  return r;
}
static void initBaseline() {
  clearState();
  put("radar","admin","0123456789abcdef");
  put("wr-sec","admin","00112233445566778899aabbccddeeff");
  // A sentinel stands for independently managed hotspot config.
  put("wr-net-v1","config","fixture-ap-config");
}
static void assertLegacyUntouched() {
  assert(flash.at("radar/admin")=="0123456789abcdef");
  assert(flash.at("wr-sec/admin")=="00112233445566778899aabbccddeeff");
  assert(flash.at("wr-net-v1/config")=="fixture-ap-config");
}
static std::string initialPassword() {
#if defined(WR_INITIAL_ADMIN_PASSWORD) && defined(WR_PROVISION_ID)
  return WR_INITIAL_ADMIN_PASSWORD;
#else
  return "0123456789abcdef";
#endif
}
static std::size_t receiptsExpected() {
#if defined(WR_INITIAL_ADMIN_PASSWORD) && defined(WR_PROVISION_ID)
  return 1;
#else
  return 0;
#endif
}
static void basicChange() {
  initBaseline();
  Security s;
  assert(s.begin() && s.ready());
  auto old=initialPassword();assertEqual(s.setupPassword(),old);
  std::string originalToken(s.csrfToken().c_str());
  auto n=commits;
  // No RF, wrong current and invalid new credential all leave NVS unchanged.
  assert(s.changePassword(old.c_str(),"fixture-new") == R::NOT_READY);
  assert(s.changePassword("fixture-wrong","fixture-new") == R::AUTH_FAILED);
  assert(s.changePassword(old.c_str(),"short") == R::INVALID);
  assert(s.changePassword(old.c_str(),old.c_str()) == R::INVALID);
  assert(commits==n);
  rfActive=true;channelFailure=true;
  assert(s.changePassword(old.c_str(),"fixture-new") == R::NOT_READY);
  channelFailure=false;
  assert(commits==n);
  const unsigned before=earlyRandomCalls;
  const char* next="fixture-change-one";
  assert(s.changePassword(old.c_str(),next)==R::OK);
  assert(earlyRandomCalls==before && liveRandomCalls==1 && s.ready());
  assert(commits==n+1);
  assertEqual(s.setupPassword(),next);
  auto r=record();
  assert(r.password==next && r.receipts.size()==receiptsExpected());
#if defined(WR_PROVISION_ID)
  assert(r.receipts[0]==WR_PROVISION_ID);
#endif
  assertLegacyUntouched();
  // Old HTTP Basic auth and old token are immediately revoked.
  WebServer server;
  server.requestHeaders["Authorization"]="Basic fixture";
  server.suppliedPassword=old;
  server.requestHeaders["X-CSRF-Token"]=originalToken;
  assert(!s.require(server,true) && server.responseStatus==401);
  server.suppliedPassword=next;
  assert(!s.require(server,true) && server.responseStatus==403);
  server.requestHeaders["X-CSRF-Token"]=s.csrfToken().c_str();
  assert(s.require(server,true));
  assert(std::string(s.csrfToken().c_str())!=originalToken);
  // Simulate boot of the SAME personalized image and another admin change.
  rfActive=false;
  Security reboot;
  assert(reboot.begin());assertEqual(reboot.setupPassword(),next);
  rfActive=true;
  assert(reboot.changePassword(next,"fixture-change-two")==R::OK);
  assert(reboot.changePassword(next,"fixture-other")==R::AUTH_FAILED);
  assert(record().receipts.size()==receiptsExpected());
  rfActive=false;Security replay;assert(replay.begin());assertEqual(replay.setupPassword(),"fixture-change-two");
}
static void failures() {
  for(int mode=0;mode<5;++mode){
    initBaseline();Security s;assert(s.begin());
    rfActive=true;
    auto old=initialPassword();
    if(mode==0)setFails=true;
    if(mode==1)commitFails=true;
    if(mode==2)commitAppliedButFailed=true;
    if(mode==3)failReadback=true;
    if(mode==4)staleReadback=true;
    assert(s.changePassword(old.c_str(),"fixture-new") == R::STORAGE);
    assert(!s.ready() && !s.setupPassword().length() && !s.csrfToken().length());
    assert(s.changePassword(old.c_str(),"fixture-other")==R::NOT_READY);
    assertLegacyUntouched();
    if(mode>=2)assert(record().password=="fixture-new"); // durable success may have happened
    // Reboot reads actual committed state; stale private macro never overwrites
    // successful persisted password.
    setFails=commitFails=commitAppliedButFailed=failReadback=staleReadback=readbackTriggered=false;
    rfActive=false;Security reboot;assert(reboot.begin());
    assertEqual(reboot.setupPassword(),mode>=2?"fixture-new":old);
  }
}
static void disappearance() {
  initBaseline();Security s;assert(s.begin());
  rfActive=true;
  auto old=initialPassword();
  assert(s.changePassword(old.c_str(),"fixture-new")==R::OK);
  flash.erase("wr-sec/admin_v2");
  assert(s.changePassword("fixture-new","fixture-other")==R::STORAGE);
  assert(!s.ready() && !flash.count("wr-sec/admin_v2")); // don't lose receipts silently
}
int main(){
  basicChange();failures();disappearance();
  std::cout<<"PASS: current credential, validation, live entropy, one-record commit, receipt replay, old Basic/CSRF rejection, NVS set/commit/readback uncertainty fail-closed, record disappearance.\n";
}
