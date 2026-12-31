// Host-side behavioral test: NVS commit/failure is modeled, not device tested.
#include "Security.h"
#include "ProvisionRecord.h"
#include "nvs.h"
#include <cassert>
#include <cstring>
#include <iostream>
#include <map>
#include <set>
#include <string>

using namespace wr;
static std::map<std::string,std::string> flash,pending;
static std::map<nvs_handle_t,std::string> handles;
static std::set<std::string> namespaces;
static nvs_handle_t counter;
static bool commitFails, entropyEnabled;
static unsigned randomCounter;

void clearState() {
  flash.clear(); pending.clear(); handles.clear(); namespaces.clear();
  counter=0; commitFails=false; entropyEnabled=false; randomCounter=0;
}
static std::string key(nvs_handle_t h,const char* k){
  return handles.at(h)+"/"+k;
}
static void put(const std::string& ns,const std::string& k,const std::string& v) {
  namespaces.insert(ns); flash[ns+"/"+k]=v;
}
esp_err_t nvs_open(const char* name,nvs_open_mode_t mode,nvs_handle_t* h){
  if(mode==NVS_READONLY && !namespaces.count(name)) return ESP_ERR_NVS_NOT_FOUND;
  namespaces.insert(name); *h=++counter;handles[*h]=name;return ESP_OK;
}
esp_err_t nvs_get_str(nvs_handle_t h,const char*k,char* buf,std::size_t* n){
  auto it=flash.find(key(h,k));
  if(it==flash.end())return ESP_ERR_NVS_NOT_FOUND;
  auto need=it->second.size()+1;
  if(*n<need)return ESP_ERR_NVS_INVALID_LENGTH;
  std::memcpy(buf,it->second.c_str(),need);*n=need;return ESP_OK;
}
esp_err_t nvs_set_str(nvs_handle_t h,const char*k,const char*v){pending[key(h,k)]=v;return ESP_OK;}
esp_err_t nvs_commit(nvs_handle_t h){
  if(commitFails)return ESP_FAIL;
  const std::string ns=handles.at(h)+"/";
  for(auto i=pending.begin();i!=pending.end();){
    if(i->first.compare(0,ns.size(),ns)==0){flash[i->first]=i->second;i=pending.erase(i);}
    else ++i;
  }
  return ESP_OK;
}
void nvs_close(nvs_handle_t h){
  const std::string ns=handles.at(h)+"/";
  for(auto i=pending.begin();i!=pending.end();) {
    if(i->first.compare(0,ns.size(),ns)==0)i=pending.erase(i);
    else ++i;
  }
  handles.erase(h);
}
void bootloader_random_enable(){assert(!entropyEnabled);entropyEnabled=true;}
void bootloader_random_disable(){assert(entropyEnabled);entropyEnabled=false;}
void esp_fill_random(void* p,size_t n){assert(entropyEnabled); auto b=(uint8_t*)p;while(n--)*b++=++randomCounter;}

static std::string bootExpected(const char* expected){
  Security s;
  assert(s.begin());
  std::string p(s.setupPassword().c_str());
  if(expected) assert(p==expected);
  assert(wr::provisioning::lowercaseHex(std::string(s.csrfToken().c_str()),32));
  assert(!entropyEnabled);
  return p;
}

int main(){
  clearState();
  const char* oldRadar="0123456789abcdef";
  const char* oldRandom="00112233445566778899aabbccddeeff";
  put("radar","admin",oldRadar);
  put("wr-sec","admin",oldRandom);
#if defined(WR_INITIAL_ADMIN_PASSWORD) && defined(WR_PROVISION_ID)
  bootExpected(WR_INITIAL_ADMIN_PASSWORD);
  assert(flash["radar/admin"]==oldRadar && flash["wr-sec/admin"]==oldRandom);
  provisioning::Record r;
  assert(provisioning::decode(flash.at("wr-sec/admin_v2"),r));
  assert(r.receipts.size()==1 && r.receipts[0]==WR_PROVISION_ID);
  assert(provisioning::replacePassword(r,"later-fixture-value"));
  std::string encoded;assert(provisioning::encode(r,encoded));
  put("wr-sec","admin_v2",encoded);
  commitFails=true; // same ID must not attempt write even if flash now errors
  bootExpected("later-fixture-value");
  assert(flash["wr-sec/admin_v2"]==encoded);
  clearState();
  commitFails=true;
  Security fail;
  assert(!fail.begin() && !fail.setupPassword().length());
  assert(!flash.count("wr-sec/admin_v2"));
#else
  bootExpected(oldRadar); // exact original generic fallback preference
  provisioning::Record r;
  assert(provisioning::apply(r,"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa","private-fixture") == provisioning::ProvisionResult::Apply);
  std::string encoded;assert(provisioning::encode(r,encoded));
  put("wr-sec","admin_v2",encoded);
  commitFails=true;
  bootExpected("private-fixture"); // generic must prioritize custom record and not write
  assert(flash["wr-sec/admin_v2"]==encoded);
  clearState();
  put("wr-sec","admin",oldRandom);
  bootExpected(oldRandom);
  clearState();
  auto first=bootExpected(nullptr);
  assert(first.size()==32);
  bootExpected(first.c_str());
#endif
  clearState();
  put("radar","admin",oldRadar);
  put("wr-sec","admin_v2","WRSEC2|broken");
  Security malformed;
  assert(!malformed.begin() && !malformed.setupPassword().length());
  assert(flash["radar/admin"]==oldRadar);
  std::cout<<"PASS: mocked NVS boot priority, replay/commit failure and fail-closed record validation.\n";
}
