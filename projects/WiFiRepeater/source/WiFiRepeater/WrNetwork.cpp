#include "WrNetwork.h"
#include "TxPowerPolicy.h"
#include <esp_arduino_version.h>
#if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3,1,3)
#include <esp_wifi_ap_get_sta_list.h>
#endif
#include <esp_netif.h>
#include <esp_wifi.h>
#include <sdkconfig.h>
#include <dhcpserver/dhcpserver.h>
#include <dhcpserver/dhcpserver_options.h>
#include <string.h>

#if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3,1,3) && defined(CONFIG_LWIP_IP_FORWARD) && CONFIG_LWIP_IP_FORWARD && defined(CONFIG_LWIP_IPV4_NAPT) && CONFIG_LWIP_IPV4_NAPT
#define WR_NAPT 1
#else
#define WR_NAPT 0
#endif
#if defined(CONFIG_LWIP_IP_FORWARD) && CONFIG_LWIP_IP_FORWARD && !WR_NAPT
#define WR_UNSAFE_FORWARD 1
#else
#define WR_UNSAFE_FORWARD 0
#endif

namespace wr {
namespace {
constexpr uint32_t MAGIC=0x57525031u;
const IPAddress ZERO(0,0,0,0), MASK(255,255,255,0);
static bool due(uint32_t n,uint32_t t){return static_cast<int32_t>(n-t)>=0;}
static bool nonzero(IPAddress ip){return ip!=ZERO;}
static uint32_t ipnum(IPAddress a){return (uint32_t(a[0])<<24)|(uint32_t(a[1])<<16)|(uint32_t(a[2])<<8)|a[3];}
static bool overlap(IPAddress a,IPAddress am,IPAddress b,IPAddress bm){
  uint32_t x=ipnum(a)&ipnum(am), y=ipnum(b)&ipnum(bm);
  return x<=(y|~ipnum(bm)) && y<=(x|~ipnum(am));
}
static bool validMask(IPAddress m){
  uint32_t t=ipnum(m); return t!=0 && ((~t)&(~t+1u))==0;
}
static int utf8len(const String& s,size_t i){
  uint8_t a=static_cast<uint8_t>(s[i]);if(a<0x80)return 1;
  int n=(a>=0xC2&&a<=0xDF)?2:(a>=0xE0&&a<=0xEF)?3:(a>=0xF0&&a<=0xF4)?4:0;
  if(!n||i+n>s.length())return 0;
  uint8_t b=static_cast<uint8_t>(s[i+1]);
  if((a==0xE0&&b<0xA0)||(a==0xED&&b>=0xA0)||(a==0xF0&&b<0x90)||(a==0xF4&&b>=0x90))return 0;
  for(int j=1;j<n;++j)if((static_cast<uint8_t>(s[i+j])&0xC0)!=0x80)return 0;
  return n;
}
static bool ssidOk(const String& s){
  if(!s.length()||s.length()>32)return false;
  for(size_t i=0;i<s.length();){int n=utf8len(s,i);if(!n||static_cast<uint8_t>(s[i])<0x20||s[i]==0x7f)return false;i+=n;}
  return true;
}
static bool pwOk(const String& s,bool allowOpen){
  if(s.length()==0)return allowOpen;
  if(s.length()<8||s.length()>63)return false;
  for(size_t i=0;i<s.length();++i)if(static_cast<uint8_t>(s[i])<0x20||static_cast<uint8_t>(s[i])>0x7E)return false;
  return true;
}
static String quoted(const String& s){
  String out;out.reserve(s.length()+8);out+='"';
  for(size_t i=0;i<s.length();){
    unsigned c=static_cast<uint8_t>(s[i]);
    if(c=='"'||c=='\\'){out+='\\';out+=char(c);++i;}
    else if(c<32){char buf[7];snprintf(buf,sizeof buf,"\\u%04x",c);out+=buf;++i;}
    else {int n=utf8len(s,i);if(!n){out+="\\uFFFD";++i;}else{for(int j=0;j<n;++j)out+=s[i+j];i+=n;}}
  }
  out+='"';return out;
}
static const char* jb(bool b){return b?"true":"false";}
template<size_t N> static void put(char (&dst)[N],const String& s){memset(dst,0,N);memcpy(dst,s.c_str(),s.length()<N?s.length():N-1);}
template<size_t N> static bool terminated(const char (&s)[N]){return memchr(s,'\0',N)!=nullptr;}
static bool alternateSubnet(IPAddress ip,IPAddress mask,IPAddress& candidate){
  const IPAddress c[]={IPAddress(192,168,50,1),IPAddress(172,23,42,1),IPAddress(10,77,77,1),IPAddress(192,168,230,1),IPAddress(172,31,250,1)};
  for(const auto& x:c)if(!overlap(ip,mask,x,MASK)){candidate=x;return true;}
  return false;
}
}

bool Network::save(const Config& next){
  if(!storageReady_||prefs_.putBytes("cfg",&next,sizeof next)!=sizeof next){error_="storage_error";return false;}
  cfg_=next;return true;
}

bool Network::begin(const String& defaultApPassword){
  if(!pwOk(defaultApPassword,false)){error_="invalid_default_ap_password";return false;}
  cfg_={};cfg_.magic=MAGIC;
  char name[24];snprintf(name,sizeof name,"Repeater-%06lX",(unsigned long)(ESP.getEfuseMac()&0xFFFFFF));
  put(cfg_.apSsid,String(name));put(cfg_.apPassword,defaultApPassword);
  storageReady_=prefs_.begin("wr-net-v1",false);
  if(storageReady_&&prefs_.isKey("cfg")){
    Config x{};bool ok=prefs_.getBytesLength("cfg")==sizeof x && prefs_.getBytes("cfg",&x,sizeof x)==sizeof x;
    ok=ok&&x.magic==MAGIC&&x.count<=kProfiles&&terminated(x.apSsid)&&terminated(x.apPassword);
    ok=ok&&ssidOk(String(x.apSsid))&&pwOk(String(x.apPassword),false);
    for(unsigned i=0;ok&&i<x.count;++i){
      ok=terminated(x.profiles[i].ssid)&&terminated(x.profiles[i].password);
      ok=ok&&ssidOk(String(x.profiles[i].ssid))&&pwOk(String(x.profiles[i].password),true);
      for(unsigned j=0;ok&&j<i;++j)if(!strcmp(x.profiles[i].ssid,x.profiles[j].ssid))ok=false;
    }
    if(ok)cfg_=x;
    else{storageReady_=false;error_="invalid_saved_config";}
  }else if(storageReady_){
    Preferences old; if(old.begin("radar",true)){
      String r=old.getString("wifi","");old.end();
      int p=r.indexOf(':');unsigned n=0;bool ok=p>0&&p<=2;
      for(int i=0;ok&&i<p;++i){char ch=r[i];if(ch<'0'||ch>'9')ok=false;else n=n*10+unsigned(ch-'0');}
      if(ok&&n>=1&&n<=32&&r.length()>=size_t(p+1+n)){
        String s=r.substring(p+1,p+1+n),pass=r.substring(p+1+n);
        if(ssidOk(s)&&pwOk(pass,true)){cfg_.count=1;put(cfg_.profiles[0].ssid,s);put(cfg_.profiles[0].password,pass);}
      }
    }
    if(!save(cfg_))storageReady_=false;
  }else error_="storage_error";
  txPowerRequestedDbm_=-1;txPowerPending_=false;txCountryKnown_=false;
  if(storageReady_&&prefs_.isKey("txdbm")){
    int saved=prefs_.getUChar("txdbm",0);
    if(validTxPowerDbm(saved))txPowerRequestedDbm_=saved;
    else txPowerError_="invalid_saved_tx_power";
  }else if(!storageReady_)txPowerError_="storage_unavailable";
  WiFi.persistent(false);WiFi.setAutoReconnect(false);
  uint32_t now=millis();reconnect_.reset(now);stationQuietUntil_=now;apRetryAt_=now;routeRetryAt_=now;
  autoScanPending_=cfg_.count>1;
  bool started=startAp();
  if(started&&error_.length()==0&&!WR_NAPT)error_="napt_unavailable";
  if(!started)apRetryAt_=now+5000;
  return true;
}

bool Network::configureApIp(IPAddress ip){
  IPAddress lease(ip[0],ip[1],ip[2],20);
  if(!WiFi.softAPConfig(ip,ip,MASK,lease))return false;
  if(WiFi.softAPIP()!=ip)return false;
  apIp_=ip;dnsReady_=false;return true;
}
bool Network::startAp(){
  if(!disableNat())stopStation();
  if(!WiFi.mode(WIFI_AP_STA)||!WiFi.softAP(cfg_.apSsid,cfg_.apPassword,1,false,4)||!configureApIp(apIp_)){
    apStarted_=false;stopStation();WiFi.mode(WIFI_STA);error_="ap_start_failed";return false;
  }
  apStarted_=true;routeRetryAt_=millis();scheduleTxPower(millis());return true;
}

bool Network::connected(){
#if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3,1,3)
  if(!WiFi.STA.connected()||!WiFi.STA.hasIP())return false;
#endif
  if(WiFi.status()!=WL_CONNECTED||!nonzero(WiFi.localIP()))return false;
  // During profile mutation, the active index no longer necessarily denotes
  // the same SSID. Keep this predicate about real connectivity; tick gates
  // promotion/NAPT separately against the intended profile.
  return true;
}
bool Network::disableNat(){
#if WR_NAPT
  if((nat_||natUnknown_)&&!WiFi.AP.enableNAPT(false)){nat_=false;natUnknown_=true;error_="napt_disable_failed";cancelStation(millis());return false;}
#endif
  nat_=false;natUnknown_=false;return true;
}
bool Network::cancelStation(uint32_t now){
  // Arduino 3.1.3 STA.disconnect() short-circuits if not associated yet.
  // Cancel an in-flight connection even during scan/authentication; otherwise
  // a new profile or manual scan can collide with the old driver's attempt.
  const esp_err_t rc=esp_wifi_disconnect();
  stationQuiet_=(rc==ESP_OK||rc==ESP_ERR_WIFI_NOT_CONNECT||
                 rc==ESP_ERR_WIFI_NOT_INIT||rc==ESP_ERR_WIFI_NOT_STARTED);
  stationQuietUntil_=now+(stationQuiet_?ReconnectPolicy::kSettleMs:1000);
  if(!stationQuiet_)error_="station_cancel_failed";
  return stationQuiet_;
}
void Network::stopStation(){
  const bool txTransition=connecting_||hadLan_||nat_||natUnknown_;
  disableNat();cancelStation(millis());connecting_=false;hadLan_=false;dnsReady_=false;
  lastIp_=ZERO;lastMask_=ZERO;lastGateway_=ZERO;lastDns_=ZERO;
  if(txTransition)scheduleTxPower(millis());
}
void Network::startStation(uint32_t n){
  if(!cfg_.count||!apStarted_||WR_UNSAFE_FORWARD||!stationQuiet_||
     !due(n,stationQuietUntil_)||scanning_)return;
#if WR_NAPT
  natUnknown_=true; // make reset mandatory before every fresh uplink
  if(!disableNat()){reconnect_.defer(n,5000);return;}
#endif
  uint8_t cursor=reconnect_.cursor();
  if(cursor>=cfg_.count){reconnect_.reset(n);cursor=0;}
#if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3,1,3)
  // Unlike WiFi.begin(), this returns the actual driver start result rather
  // than a status that may still describe the preceding connection.
  if(!WiFi.STA.begin(false)){retryStation(millis(),"upstream_connect_failed");return;}
  // Native association can precede GOT_IP (and therefore connected()).
  // Cancel stale association before configuring the next saved credential.
  if(WiFi.STA.connected()){cancelStation(millis());return;}
  if(!WiFi.STA.connect(cfg_.profiles[cursor].ssid,cfg_.profiles[cursor].password)){
    retryStation(millis(),"upstream_connect_failed");return;
  }
#else
  WiFi.begin(cfg_.profiles[cursor].ssid,cfg_.profiles[cursor].password);
#endif
  connecting_=true;startedAt_=millis();error_="connecting";scheduleTxPower(startedAt_);
}
void Network::retryStation(uint32_t n,const char* reason){
  const bool lost=(hadLan_||nat_)&&strcmp(reason,"upstream_disconnected")==0;
  stopStation();if(stationQuiet_)error_=reason;
  if(lost){
    reconnect_.lost(n,cfg_.count);
    if(cfg_.count>1){
      if(scanning_)autoScanActive_=true;
      else autoScanPending_=true;
    }
  }else reconnect_.failure(n,cfg_.count);
}

bool Network::configureDns(IPAddress dns){
  if(!nonzero(dns))return false;
  esp_netif_t* ap=esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");if(!ap)return false;
  esp_err_t r=esp_netif_dhcps_stop(ap);
  if(r!=ESP_OK&&r!=ESP_ERR_ESP_NETIF_DHCP_ALREADY_STOPPED)return false;
  esp_netif_dns_info_t di{};di.ip.type=ESP_IPADDR_TYPE_V4;di.ip.u_addr.ip4.addr=static_cast<uint32_t>(dns);
  bool ok=esp_netif_set_dns_info(ap,ESP_NETIF_DNS_MAIN,&di)==ESP_OK;
  dhcps_offer_t offer=OFFER_DNS;
  ok=(esp_netif_dhcps_option(ap,ESP_NETIF_OP_SET,ESP_NETIF_DOMAIN_NAME_SERVER,&offer,sizeof offer)==ESP_OK)&&ok;
  r=esp_netif_dhcps_start(ap);
  ok=(r==ESP_OK||r==ESP_ERR_ESP_NETIF_DHCP_ALREADY_STARTED)&&ok;
  esp_netif_dns_info_t actual{};
  ok=ok&&esp_netif_get_dns_info(ap,ESP_NETIF_DNS_MAIN,&actual)==ESP_OK&&actual.ip.type==ESP_IPADDR_TYPE_V4&&actual.ip.u_addr.ip4.addr==static_cast<uint32_t>(dns);
  if(ok&&WiFi.softAPgetStationNum())leaseRenew_=true;
  return ok;
}


void Network::tick(){
  uint32_t now=millis();updateScan(now);
  if(apStarted_&&!WiFi.softAPgetStationNum())leaseRenew_=false;
  if(apStarted_&&!apReady()){apStarted_=false;stopStation();apRetryAt_=now+5000;error_="ap_lost";}
  if(apPending_&&due(now,apDue_)&&!scanning_){apPending_=false;apRetryAt_=now;if(!startAp())apRetryAt_=now+5000;return;}
  if(!apStarted_&&!scanning_&&due(now,apRetryAt_)){apRetryAt_=now+5000;if(!startAp())return;}
  if(!apStarted_)return;
  tickTxPower(now);
  if(profilesPending_&&due(now,profilesDue_)&&!scanning_){
    profilesPending_=false;stopStation();
    reconnect_.reset(now,pendingCursor_,ReconnectPolicy::kSettleMs);
    pendingCursor_=0;autoScanPending_=false;
    if(!cfg_.count)error_="no_upstream_profile";
    return;
  }
  if(WR_UNSAFE_FORWARD){error_="napt_unavailable";return;}
  if(!stationQuiet_){
    if(due(now,stationQuietUntil_))cancelStation(now);
    return;
  }
  if(connected()&&!connecting_&&!hadLan_){stopStation();return;}
  if(connected()&&!profilesPending_&&
     (reconnect_.cursor()>=cfg_.count||WiFi.SSID()!=String(cfg_.profiles[reconnect_.cursor()].ssid))){
    retryStation(now,"upstream_ssid_mismatch");return;
  }
  if(connected()){
    connecting_=false;
    IPAddress ip=WiFi.localIP(),mask=WiFi.subnetMask(),gw=WiFi.gatewayIP(),dns=WiFi.dnsIP(0);
    if(!nonzero(dns))dns=WiFi.dnsIP(1);
    bool changed=!hadLan_||ip!=lastIp_||mask!=lastMask_||gw!=lastGateway_||dns!=lastDns_;
    if(!hadLan_)scheduleTxPower(now);
    hadLan_=true;
    if(changed){
      if(!disableNat()){retryStation(now,"napt_disable_failed");return;}
      lastIp_=ip;lastMask_=mask;lastGateway_=gw;lastDns_=dns;dnsReady_=false;routeRetryAt_=now;
    }
    if(!validMask(mask)){retryStation(now,"invalid_upstream_mask");return;}
    conflict_=overlap(ip,mask,apIp_,MASK);
    if(conflict_){
      IPAddress next;
      if(!disableNat()||!alternateSubnet(ip,mask,next)||!configureApIp(next)){
        retryStation(now,"subnet_conflict_no_safe_route");return;
      }
      conflict_=false;leaseRenew_=true;
      if(WiFi.softAPgetStationNum())esp_wifi_deauth_sta(0);
      if(!connected()){retryStation(now,"upstream_lost_during_ap_readdress");return;}
      routeRetryAt_=now;
    }
#if WR_NAPT
    if((!dnsReady_||!nat_)&&due(now,routeRetryAt_)){
      if(!nonzero(gw)||!nonzero(dns)){retryStation(now,"upstream_gateway_or_dns_missing");return;}
      if(!dnsReady_){dnsReady_=configureDns(dns);if(!dnsReady_){retryStation(now,"dhcp_dns_setup_failed");return;}}
      if(!WiFi.AP.enableNAPT(true)){retryStation(now,"napt_enable_failed");return;}
      nat_=true;natUnknown_=false;
    }
    if(nat_){reconnect_.success();error_="";}
#else
    reconnect_.success();error_="napt_unavailable";
#endif
  }else if(hadLan_||nat_){retryStation(now,"upstream_disconnected");}
  else if(connecting_){
    // The SDK can retry its very first failed association even when AutoReconnect
    // is disabled. Do not interpret a stale/transient WL_* value as final.
    if(!scanning_&&uint32_t(now-startedAt_)>=ReconnectPolicy::kAttemptMs)
      retryStation(now,"upstream_connection_timeout");
  }
  // Launch queued scan only when neither configuration nor association can
  // collide. Cache/coalesce polls, and allow the next station attempt after
  // every scan (including failure) instead of endlessly rescanning.
  if((scanQueued_||autoScanPending_)&&ReconnectPolicy::canScan(
       apStarted_,connecting_,scanning_,apPending_||profilesPending_,
       stationQuiet_&&due(now,stationQuietUntil_))){
    startScan(now);return;
  }
  if(!connected()&&!connecting_&&!scanning_&&!profilesPending_&&!apPending_&&cfg_.count&&
     stationQuiet_&&due(now,stationQuietUntil_)&&reconnect_.ready(now))startStation(now);
  else if(!cfg_.count&&error_.length()==0)error_="no_upstream_profile";
}

void Network::startScan(uint32_t now){
  autoScanActive_=autoScanPending_;autoScanPending_=false;scanQueued_=false;
  WiFi.scanDelete();int16_t r=WiFi.scanNetworks(true,false,false,200);
  scanAt_=now;
  if(r==WIFI_SCAN_FAILED){
    autoScanActive_=false;scanError_="scan_start_failed";scanned_=true;
    // Driver refused the scan; do not let trailing polls continuously retry.
    stationQuietUntil_=now+ReconnectPolicy::kSettleMs;return;
  }
  scanning_=true;scanError_="";
  updateScan(now);
}
void Network::updateScan(uint32_t now){
  if(!scanning_)return;
  int16_t n=WiFi.scanComplete();
  bool timedOut=uint32_t(now-scanAt_)>=ReconnectPolicy::kScanMs;
  if(n==WIFI_SCAN_RUNNING&&!timedOut)return;
  if(n==WIFI_SCAN_RUNNING){
    // scanComplete checks the SDK's SCANNING bit before its own timeout,
    // and scanDelete cannot clear that bit. Explicitly stop the driver and
    // give its asynchronous SCAN_DONE event a bounded settling interval.
    // Do not start a newer scan or station attempt in this interval.
    if(!scanStopping_){
      esp_wifi_scan_stop();scanStopping_=true;scanStopAt_=now;return;
    }
    if(uint32_t(now-scanStopAt_)<1000)return;
  }
  String list="[";
  if(n>=0&&!scanStopping_){
    unsigned count=0;
    int32_t visible[kProfiles];for(auto& value:visible)value=INT32_MIN;
    for(int i=0;i<n&&i<256;++i){
      String ssid=WiFi.SSID(i);if(!ssidOk(ssid))continue;
      int32_t rssi=WiFi.RSSI(i);
      if(autoScanActive_&&!profilesPending_&&!connected()){
        bool secure=WiFi.encryptionType(i)!=WIFI_AUTH_OPEN;
        for(unsigned j=0;j<cfg_.count;++j){
          if(secure!=(cfg_.profiles[j].password[0]!=0))continue;
          if(ssid==String(cfg_.profiles[j].ssid)&&rssi>visible[j])visible[j]=rssi;
        }
      }
      if(count>=32)continue;
      if(count++)list+=',';
      list+="{\"ssid\":";list+=quoted(ssid);list+=",\"rssi\":";list+=String(rssi);
      list+=",\"secure\":";list+=jb(WiFi.encryptionType(i)!=WIFI_AUTH_OPEN);list+=",\"channel\":";list+=String(WiFi.channel(i));list+='}';
    }
    if(autoScanActive_&&!profilesPending_&&!connected())
      reconnect_.preferVisible(visible,cfg_.count);
    scanError_="";
  }else{
    scanError_="scan_failed";
    // The driver may have finished before the queued SCAN_DONE event.
    // Even on timeout, subsequent station connect proceeds only after
    // explicit scan cancellation and this additional quiet interval.
    esp_wifi_scan_stop();stationQuietUntil_=now+ReconnectPolicy::kSettleMs;
  }
  list+=']';scanCache_=list;WiFi.scanDelete();
  scanning_=false;scanStopping_=false;autoScanActive_=false;scanned_=true;scanAt_=now;
}
String Network::scanJson(){
  uint32_t now=millis();updateScan(now);
  if(!scanning_&&!scanQueued_&&(!scanned_||uint32_t(now-scanAt_)>=ReconnectPolicy::kScanCacheMs)){
    scanQueued_=true;scanError_="";
  }
  String s="{\"scanning\":";s+=jb(scanning_||scanQueued_);
  s+=",\"queued\":";s+=jb(scanQueued_);
  s+=",\"networks\":";s+=scanCache_;s+=",\"error\":";s+=quoted(scanError_);s+='}';return s;
}

String Network::profilesJson(){
  String s="{\"profiles\":[";
  for(unsigned i=0;i<cfg_.count;++i){if(i)s+=',';s+="{\"ssid\":";s+=quoted(String(cfg_.profiles[i].ssid));s+='}';}
  s+="]}";return s;
}
bool Network::upsertProfile(const String& ssid,const String& password){
  if(!ssidOk(ssid)||!pwOk(password,true))return false;
  Config next=cfg_;unsigned i=0;
  for(;i<cfg_.count;++i)if(ssid==String(cfg_.profiles[i].ssid))break;
  if(i==cfg_.count){if(i==kProfiles)return false;++next.count;}
  for(unsigned j=i;j>0;--j)next.profiles[j]=next.profiles[j-1];
  put(next.profiles[0].ssid,ssid);put(next.profiles[0].password,password);
  if(!save(next))return false;
  profilesPending_=true;pendingCursor_=0;profilesDue_=millis()+1200;return true;
}
bool Network::removeProfile(const String& ssid){
  unsigned i=0;for(;i<cfg_.count;++i)if(ssid==String(cfg_.profiles[i].ssid))break;
  if(i==cfg_.count)return false;
  Config next=cfg_;for(unsigned j=i+1;j<next.count;++j)next.profiles[j-1]=next.profiles[j];
  --next.count;next.profiles[next.count]={};
  if(!save(next))return false;
  profilesPending_=true;pendingCursor_=0;profilesDue_=millis()+1200;return true;
}
bool Network::connectProfile(const String& ssid){
  if(!ssidOk(ssid))return false;
  for(uint8_t i=0;i<cfg_.count;++i){
    if(ssid!=String(cfg_.profiles[i].ssid))continue;
    if(!profilesPending_&&connected()&&WiFi.SSID()==ssid)return true;
    // NVS remains unchanged. Manual choice wins the next attempt, and
    // normal saved-profile fallback resumes if the selected AP is missing.
    pendingCursor_=i;profilesPending_=true;profilesDue_=millis()+1200;
    return true;
  }
  return false;
}
bool Network::setAp(const String& ssid,const String& password){
  if(!ssidOk(ssid)||!pwOk(password,false))return false;
  Config next=cfg_;put(next.apSsid,ssid);put(next.apPassword,password);
  if(!save(next))return false;
  apPending_=true;apDue_=millis()+1200;return true;
}

bool Network::setTxPower(int dbm){
  if(!validTxPowerDbm(dbm)){txPowerError_="invalid_tx_power";return false;}
  if(!storageReady_){txPowerError_="storage_unavailable";return false;}
  uint8_t v=static_cast<uint8_t>(dbm);
  if(prefs_.getUChar("txdbm",0)!=v){
    if(prefs_.putUChar("txdbm",v)!=sizeof v||prefs_.getUChar("txdbm",0)!=v){txPowerError_="storage_error";return false;}
  }
  txPowerRequestedDbm_=dbm;scheduleTxPower(millis());return true;
}
void Network::scheduleTxPower(uint32_t n){
  if(!validTxPowerDbm(txPowerRequestedDbm_))return;
  txPowerPending_=true;txPowerPollAt_=n;txPowerRetryAt_=n;txPowerError_="pending_apply";
}
void Network::tickTxPower(uint32_t n){
  if(!validTxPowerDbm(txPowerRequestedDbm_)||!due(n,txPowerPollAt_))return;
  txPowerPollAt_=n+2000;
  wifi_country_t country{};
  if(esp_wifi_get_country(&country)!=ESP_OK){
    txPowerError_="country_read_failed";txPowerPending_=true;
    if(due(n,txPowerRetryAt_))txPowerRetryAt_=n+10000;
    return;
  }
  bool regionChanged=txCountryKnown_&&(memcmp(txCountry_,country.cc,3)!=0||txCountryStart_!=country.schan||txCountryChannels_!=country.nchan||txCountryPolicy_!=int(country.policy));
  // country.max_tx_power is mutable through set_max_tx_power; NOT an independent limit.
  memcpy(txCountry_,country.cc,3);txCountryStart_=country.schan;txCountryChannels_=country.nchan;txCountryPolicy_=int(country.policy);txCountryKnown_=true;
  if(regionChanged){txPowerPending_=true;txPowerRetryAt_=n;txPowerError_="pending_apply";}
  int8_t raw=0;bool ok=esp_wifi_get_max_tx_power(&raw)==ESP_OK;
  TxPowerReadback observed=classifyTxPowerReadback(txPowerRequestedDbm_,ok,raw);
  if(observed==TxPowerReadback::Unavailable){
    txPowerError_="driver_read_failed";txPowerPending_=true;
    if(due(n,txPowerRetryAt_))txPowerRetryAt_=n+10000;
    return;
  }
  if(!txPowerPending_){
    if(observed==TxPowerReadback::Matched){txPowerError_="";return;}
    if(observed==TxPowerReadback::DriverLimited){txPowerError_="driver_limited";return;}
    txPowerPending_=true;txPowerRetryAt_=n;txPowerError_="above_requested";
  }
  if(!due(n,txPowerRetryAt_))return;
  if(observed==TxPowerReadback::Matched){txPowerPending_=false;txPowerError_="";return;}
  // Request the supported driver ceiling; never change country code/policy/PHY settings.
  if(esp_wifi_set_max_tx_power(txPowerQuarterDbm(txPowerRequestedDbm_))!=ESP_OK){
    txPowerError_="driver_set_failed";txPowerRetryAt_=n+10000;return;
  }
  ok=esp_wifi_get_max_tx_power(&raw)==ESP_OK;
  observed=classifyTxPowerReadback(txPowerRequestedDbm_,ok,raw);
  if(observed==TxPowerReadback::Matched){txPowerPending_=false;txPowerError_="";}
  else if(observed==TxPowerReadback::DriverLimited){txPowerPending_=false;txPowerError_="driver_limited";}
  else {txPowerError_=observed==TxPowerReadback::AboveRequested?"above_requested":"driver_read_failed";txPowerRetryAt_=n+10000;}
}
String Network::apSsid(){return apStarted_?WiFi.softAPSSID():String(cfg_.apSsid);}
bool Network::naptActive(){return nat_&&apStarted_&&connected();}
String Network::statusJson(){
  bool lan=connected();String s; s.reserve(420);
  s="{\"ap\":";s+=jb(apStarted_);s+=",\"apSsid\":";s+=quoted(apSsid());
  s+=",\"apIp\":";s+=quoted(apStarted_?WiFi.softAPIP().toString():String(""));
  s+=",\"apClients\":";s+=String(apStarted_?WiFi.softAPgetStationNum():0);
  s+=",\"lan\":";s+=jb(lan);s+=",\"ssid\":";s+=quoted(lan?WiFi.SSID():String(""));
  s+=",\"ip\":";s+=quoted(lan?WiFi.localIP().toString():String(""));
  s+=",\"gateway\":";s+=quoted(lan?WiFi.gatewayIP().toString():String(""));
  s+=",\"dns\":";s+=quoted(lan&&nonzero(lastDns_)?lastDns_.toString():String(""));
  s+=",\"rssi\":";s+=lan?String(WiFi.RSSI()):String("null");
  s+=",\"naptAvailable\":";s+=jb(WR_NAPT);s+=",\"naptActive\":";s+=jb(naptActive());
  s+=",\"subnetConflict\":";s+=jb(conflict_);s+=",\"dnsReady\":";s+=jb(dnsReady_&&lan);
  s+=",\"leaseRenewRequired\":";s+=jb(leaseRenew_);s+=",\"storageReady\":";s+=jb(storageReady_);
  int8_t rawTx=0;bool txRead=esp_wifi_get_max_tx_power(&rawTx)==ESP_OK&&validTxPowerReadbackQuarter(rawTx);
  s+=",\"txPowerRequestedDbm\":";s+=validTxPowerDbm(txPowerRequestedDbm_)?String(txPowerRequestedDbm_):String("null");
  s+=",\"txPowerDbm\":";s+=txRead?String(float(rawTx)/4.0f,2):String("null");
  String txErr=txPowerError_;
  if(!txRead&&txErr.length()==0)txErr="driver_read_failed";
  s+=",\"txPowerError\":";s+=quoted(txErr);
  s+=",\"connectionState\":";
  s+=quoted(!apStarted_?"ap_unavailable":profilesPending_?"switch_pending":lan?"connected":
            connecting_?"connecting":!cfg_.count?"no_profile":
            (scanning_||scanQueued_||autoScanPending_)?"scan_wait":"retry_wait");
  uint8_t target=profilesPending_?pendingCursor_:reconnect_.cursor();
  s+=",\"connectingSsid\":";
  s+=quoted((profilesPending_||!lan)&&target<cfg_.count?String(cfg_.profiles[target].ssid):String(""));
  s+=",\"retryInMs\":";s+=String(!lan&&!connecting_&&!profilesPending_&&cfg_.count?reconnect_.remaining(millis()):0);
  s+=",\"lastError\":";s+=quoted(error_);s+='}';return s;
}

String Network::clientsJson(){
  if(!apStarted_)return "{\"available\":false,\"ipAvailable\":false,\"count\":0,\"clients\":[],\"error\":\"ap_not_ready\"}";
  wifi_sta_list_t stations{};
  if(esp_wifi_ap_get_sta_list(&stations)!=ESP_OK||stations.num<0||stations.num>int(sizeof stations.sta/sizeof stations.sta[0]))
    return "{\"available\":false,\"ipAvailable\":false,\"count\":0,\"clients\":[],\"error\":\"station_query_failed\"}";
  bool haveIp=false;
#if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3,1,3)
  wifi_sta_mac_ip_list_t mapped{};
  haveIp=esp_wifi_ap_get_sta_list_with_ip(&stations,&mapped)==ESP_OK&&mapped.num>=0&&mapped.num<=int(sizeof mapped.sta/sizeof mapped.sta[0]);
#endif
  String s="{\"available\":true,\"ipAvailable\":";s+=jb(haveIp);s+=",\"count\":";s+=String(stations.num);s+=",\"clients\":[";
  for(int i=0;i<stations.num;++i){
    if(i)s+=',';
    const auto& st=stations.sta[i];char mac[18];snprintf(mac,sizeof mac,"%02X:%02X:%02X:%02X:%02X:%02X",(unsigned)st.mac[0],(unsigned)st.mac[1],(unsigned)st.mac[2],(unsigned)st.mac[3],(unsigned)st.mac[4],(unsigned)st.mac[5]);
    s+="{\"mac\":";s+=quoted(String(mac));s+=",\"rssi\":";s+=String(int(st.rssi));s+=",\"ip\":";bool matched=false;
#if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3,1,3)
    if(haveIp)for(int j=0;j<mapped.num;++j){if(!memcmp(st.mac,mapped.sta[j].mac,6)&&mapped.sta[j].ip.addr){s+=quoted(IPAddress(mapped.sta[j].ip.addr).toString());matched=true;break;}}
#endif
    if(!matched)s+="null";
    s+='}';
  }
  s+="],\"error\":\"\"}";return s;
}
bool Network::apReady(){return apStarted_&&nonzero(WiFi.softAPIP())&&((WiFi.getMode()&WIFI_MODE_AP)!=0);}
}

