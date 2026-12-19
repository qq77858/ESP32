#include <Arduino.h>
#include <string.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Update.h>
#include <Preferences.h>
#include <ESPmDNS.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include "ui.h"
#include "RadarView.h"
#include "NetworkPolicy.h"
#include "RadarBluetooth.h"

static constexpr int RADAR_RX = 12; // radar TX
static constexpr int RADAR_TX = 13; // radar RX
static constexpr uint32_t RADAR_BAUD = 256000;
HardwareSerial radar(1);

static constexpr uint8_t HEAD[] = {0xF4,0xF3,0xF2,0xF1};
static constexpr uint8_t TAIL[] = {0xF8,0xF7,0xF6,0xF5};
uint8_t buf[128], sample[64];
size_t used=0, sampleLen=0;
uint32_t bytes=0, frames=0, rejected=0, lastFrame=0, lastPrint=0;
uint8_t status=0, movingEnergy=0, staticEnergy=0, mode=0;
uint16_t movingCm=0, staticCm=0, detectionCm=0;
bool haveFrame=false;
radar_bt::Controller bt;
void bluetoothAction(radar_bt::Action action);
void bluetoothAck(uint8_t command,uint16_t code);
uint16_t le16(const uint8_t* p) { return uint16_t(p[0]) | (uint16_t(p[1])<<8); }
void drop(size_t n) { memmove(buf,buf+n,used-n); used-=n; }
void feed(uint8_t v) {
  ++bytes;
  if(sampleLen<sizeof(sample)) sample[sampleLen++]=v;
  if(used==sizeof(buf)) { drop(1); ++rejected; }
  buf[used++]=v;
  while(used>=4) {
    bool ack=memcmp(buf,radar_bt::CommandHead,4)==0;
    if(!ack && memcmp(buf,HEAD,4)!=0) { drop(1); ++rejected; continue; }
    if(used<6) return;
    uint16_t len=le16(buf+4);
    if(len<(ack?4:13) || len>sizeof(buf)-10) { drop(1); ++rejected; continue; }
    size_t total=len+10;
    if(used<total) return;
    if(ack){
      uint8_t cmd;uint16_t code;
      if(!radar_bt::decodeAck(buf,total,cmd,code)){drop(1);++rejected;continue;}
      drop(total);bluetoothAck(cmd,code);continue;
    }
    if(memcmp(buf+6+len,TAIL,4)!=0 || buf[7]!=0xAA ||
       buf[6+len-2]!=0x55 || buf[6+len-1]!=0 ||
       !((buf[6]==2 && len==13) || (buf[6]==1 && len>=13))) {
      drop(1); ++rejected; continue;
    }
    mode=buf[6]; status=buf[8]; movingCm=le16(buf+9); movingEnergy=buf[11];
    staticCm=le16(buf+12); staticEnergy=buf[14]; detectionCm=le16(buf+15);
    ++frames; lastFrame=millis(); haveFrame=true;
    drop(total);
  }
}
static const char* VERSION="1.2.0";
NetworkPolicy policy;
WebServer server(80);
Preferences prefs;
String ssid, wifiPass, adminPass, name, csrf;
bool ap=false, lan=false, mdns=false, rebootPending=false, joinPending=false, forceAP=false;
uint32_t rebootAt=0, joinAt=0, pressAt=0, bootAt=0, lastStopAttempt=0;
bool stopAttempted=false;
bool pressLatched=false, bootVerified=false;
String uploadError;
size_t uploadExpected=0, uploadBytes=0, headerLen=0;
uint8_t appHeader[36];
bool uploadSeen=false, uploadOk=false, uploadBegun=false;
void bluetoothAction(radar_bt::Action action){
  if(action==radar_bt::Nothing)return;
  if(action==radar_bt::Set){
    // Before changing the module invalidate the remembered setting, including across reset.
    if(prefs.putChar("blelast",-1)!=1){bluetoothAction(bt.fail(millis(),"storage_error"));return;}
    bt.lastSetting=-1;
  }
  uint8_t command[14];size_t n=radar_bt::encode(action,bt.desired,command);
  if(n && radar.write(command,n)!=n && action!=radar_bt::Exit)
    bluetoothAction(bt.fail(millis(),"uart_write_failed"));
}
void bluetoothAck(uint8_t command,uint16_t code){
  bluetoothAction(bt.ack(millis(),command,code,frames));
}
void bluetoothTick(){
  static radar_bt::Result previous=radar_bt::Unset;
  bluetoothAction(bt.tick(millis(),frames));
  if(previous!=bt.result && bt.result==radar_bt::Succeeded){
    if(prefs.putChar("blelast",bt.lastSetting)!=1){
      // Device accepted the write; cache may be unavailable after ESP reset.
      Serial.println("{\"event\":\"radar_bluetooth_cache_failed\"}");
    }
    Serial.printf("{\"event\":\"radar_bluetooth_configured\",\"enabled\":%s}\n",bt.lastSetting?"true":"false");
  } else if(previous!=bt.result && bt.result==radar_bt::Failed){
    Serial.printf("{\"event\":\"radar_bluetooth_failed\",\"reason\":\"%s\"}\n",bt.error);
  }
  previous=bt.result;
}


String randomHex() {
  char b[17];
  snprintf(b,sizeof b,"%08lx%08lx",(unsigned long)esp_random(),(unsigned long)esp_random());
  return String(b);
}
bool elapsed(uint32_t t,uint32_t ms){return uint32_t(millis()-t)>=ms;}
void info(){
  Serial.printf("{\"version\":\"%s\",\"device\":\"%s\",\"admin_user\":\"admin\",\"setup_password\":\"%s\",\"lan_ip\":\"%s\",\"ap_ip\":\"%s\",\"rx_pin\":%d,\"tx_pin\":%d}\n",
    VERSION,name.c_str(),adminPass.c_str(),WiFi.localIP().toString().c_str(),ap?"192.168.4.1":"",RADAR_RX,RADAR_TX);
}
void startAP(){
  if(ap)return;
  uint32_t now=millis();
  if(policy.apAttempted&&!NetworkPolicy::due(now,policy.lastAPAttempt,NetworkPolicy::AP_START_RETRY_MS))return;
  policy.markAPAttempt(now);
  WiFi.mode(WIFI_AP_STA);
  ap=WiFi.softAP(name.c_str(),adminPass.c_str(),1,false,2);
  if(ap){policy.markOpened(millis());Serial.printf("{\"event\":\"setup_ap_started\",\"ssid\":\"%s\",\"ip\":\"192.168.4.1\"}\n",name.c_str());}
}
void stopAP(){
  if(!ap)return;
  if(stopAttempted&&!elapsed(lastStopAttempt,15000))return;
  stopAttempted=true;lastStopAttempt=millis();
  if(!WiFi.softAPdisconnect(true))return;
  WiFi.mode(WIFI_STA);ap=false;policy.markClosed(millis());
  Serial.println("{\"event\":\"setup_ap_stopped\"}");
}
void connectSaved(){
  lan=false; policy.resetConnection(millis(),ssid.length()>0);
  if(mdns){MDNS.end();mdns=false;}
  WiFi.disconnect(false,false);
  WiFi.mode(ap?WIFI_AP_STA:WIFI_STA);
  if(ssid.length()){policy.markAttempt(millis());WiFi.begin(ssid.c_str(),wifiPass.c_str());}
  else startAP();
}
void networkTick(){
  uint32_t now=millis();
  bool connected=WiFi.status()==WL_CONNECTED && WiFi.localIP()!=IPAddress(0,0,0,0);
  policy.observe(now,connected);
  if(connected&&!lan){
    lan=true;mdns=MDNS.begin(name.c_str());if(mdns)MDNS.addService("http","tcp",80);
    Serial.printf("{\"event\":\"lan_connected\",\"ip\":\"%s\",\"hostname\":\"%s.local\"}\n",WiFi.localIP().toString().c_str(),name.c_str());
  } else if(!connected&&lan){
    lan=false;if(mdns){MDNS.end();mdns=false;}Serial.println("{\"event\":\"lan_disconnected\"}");
  }
  bool clients=ap&&WiFi.softAPgetStationNum()>0;
  policy.observeClients(now,clients);
  bool busy=uploadBegun||Update.isRunning()||rebootPending||joinPending||bt.busy();
  if(!busy){
    if(policy.wantOpen(now,forceAP))startAP();
    // Controlled reconnection. Do not run the SDK's independent auto-retry loop.
    if(policy.wantRetry(now,clients)){policy.markAttempt(now);if(!WiFi.reconnect())WiFi.begin(ssid.c_str(),wifiPass.c_str());}
    if(policy.wantClose(now,forceAP,busy))stopAP();
  }
  if(digitalRead(0)==LOW){
    if(!pressAt)pressAt=now;
    if(!pressLatched && elapsed(pressAt,5000)){pressLatched=true;forceAP=true;if(!busy)startAP();}
  }else{pressAt=0;pressLatched=false;}
}
String statusJson(){
  bool fresh=haveFrame && !elapsed(lastFrame,2000) && !bt.busy();
  String s; s.reserve(500);
  s="{\"version\":\""; s+=VERSION; s+="\",\"device\":\"";s+=name;
  s+="\",\"lan\":";s+=(lan?"true":"false");s+=",\"ip\":\"";s+=lan?WiFi.localIP().toString():"";s+="\"";
  s+=",\"ap\":";s+=(ap?"true":"false");s+=",\"wifi_attempts\":";s+=policy.attempts;s+=",\"connected\":";s+=(fresh?"true":"false");
  s+=",\"uart_bytes\":";s+=bytes;s+=",\"valid_reports\":";s+=frames;s+=",\"discarded_bytes\":";s+=rejected;
  s+=",\"rx_pin\":";s+=RADAR_RX;s+=",\"tx_pin\":";s+=RADAR_TX;
  s+=",\"present\":";s+=fresh&&status<=3?(status?"true":"false"):"null";
  if(fresh){
    s+=",\"target_status\":";s+=status;s+=",\"moving_cm\":";s+=movingCm;
    s+=",\"static_cm\":";s+=staticCm;s+=",\"moving_energy\":";s+=movingEnergy;
    s+=",\"static_energy\":";s+=staticEnergy;s+=",\"detection_cm\":";s+=detectionCm;
  }
  s+=",\"radar_bluetooth_last_setting\":";s+=bt.lastSetting<0?"null":bt.lastSetting?"true":"false";
  s+=",\"radar_bluetooth_busy\":";s+=bt.busy()?"true":"false";
  s+=",\"radar_bluetooth_result\":\"";
  s+=bt.result==radar_bt::Pending?"pending":bt.result==radar_bt::Succeeded?"success":bt.result==radar_bt::Failed?"failed":"idle";
  s+="\",\"radar_bluetooth_error\":\"";s+=bt.error;s+="\"";
  s+="}"; return s;
}
bool authorized(){ return server.authenticate("admin",adminPass.c_str()); }
bool auth(){if(authorized())return true;server.requestAuthentication();return false;}
bool tokenValid(){return server.header("X-OTA-Token")==csrf;}
bool mutate(){if(!auth())return false;if(!tokenValid()){server.send(403,"text/plain","Invalid session token");return false;}return true;}
void noCache(){server.sendHeader("Cache-Control","no-store");}
void root(){
  if(!auth())return;
  String page(FPSTR(PAGE));page.replace("__TOKEN__",csrf);
  noCache();server.send(200,"text/html; charset=utf-8",page);
}
void configBluetooth(){
  if(!mutate())return;
  if(bt.busy()||uploadBegun||Update.isRunning()||rebootPending||joinPending){server.send(409,"text/plain","Device busy");return;}
  if(!haveFrame||elapsed(lastFrame,2000)){server.send(503,"text/plain","Radar not connected");return;}
  String enabled=server.arg("enabled");
  if(enabled!="0"&&enabled!="1"){server.send(400,"text/plain","Invalid Bluetooth setting");return;}
  bluetoothAction(bt.start(millis(),enabled=="1"));
  server.send(202,"application/json",statusJson());
}
void configWifi(){
  if(!mutate())return;
  if(Update.isRunning()||rebootPending||bt.busy()){server.send(409,"text/plain","Device busy");return;}
  String a=server.arg("ssid"),b=server.arg("password");
  if(a.length()<1||a.length()>32||b.length()>63||(b.length()>0&&b.length()<8)){
    server.send(400,"text/plain","Invalid SSID or password length");return;
  }
  // Save as a single record: SSID length followed by SSID and password.
  String record=String((int)a.length())+":"+a+b;
  if(prefs.putString("wifi",record)!=record.length()){server.send(500,"text/plain","Storage error");return;}
  ssid=a;wifiPass=b;forceAP=false;
  server.send(200,"text/plain","Saved. Connecting; keep this page open to see the LAN address.");
  joinPending=true;joinAt=millis();
}
void clearWifi(){
  if(!mutate())return;
  if(Update.isRunning()||rebootPending||bt.busy()){server.send(409,"text/plain","Device busy");return;}
  prefs.remove("wifi");ssid="";wifiPass="";forceAP=false;
  server.send(200,"text/plain","Wi-Fi cleared. Reconnect to setup hotspot.");
  joinPending=true;joinAt=millis();
}
void failUpload(const char* why){
  if(!uploadError.length()) uploadError=why;
  if(uploadBegun){Update.abort();uploadBegun=false;}
}
bool validAppHeader(){
  return appHeader[0]==0xE9 && appHeader[12]==9 && appHeader[13]==0 &&
    appHeader[32]==0x32 && appHeader[33]==0x54 && appHeader[34]==0xCD && appHeader[35]==0xAB;
}
void uploadData(){
  HTTPUpload& u=server.upload();
  if(u.status==UPLOAD_FILE_START){
    if(uploadBegun)Update.abort();
    uploadSeen=true;uploadOk=false;uploadBegun=false;uploadError="";uploadBytes=0;headerLen=0;uploadExpected=0;
    if(!authorized()||!tokenValid()){failUpload("Not authorized");return;}
    if(rebootPending||joinPending||bt.busy()){failUpload("Device busy");return;}
    if(u.name!="firmware"){failUpload("Wrong form field");return;}
    String sizeText=server.header("X-Firmware-Size");
    uploadExpected=strtoul(sizeText.c_str(),nullptr,10);
    const esp_partition_t* next=esp_ota_get_next_update_partition(nullptr);
    if(uploadExpected<256||!next||uploadExpected>next->size){failUpload("Invalid firmware size");return;}
    if(!Update.begin(uploadExpected,U_FLASH)){failUpload("Update.begin failed");return;}
    uploadBegun=true;
  } else if(u.status==UPLOAD_FILE_WRITE){
    if(!uploadBegun||uploadError.length())return;
    if(u.currentSize>uploadExpected-uploadBytes){failUpload("Size mismatch");return;}
    size_t i=0;
    if(headerLen<sizeof(appHeader)){
      size_t take=min(u.currentSize,sizeof(appHeader)-headerLen);
      memcpy(appHeader+headerLen,u.buf,take);headerLen+=take;i=take;
      if(headerLen==sizeof(appHeader)){
        if(!validAppHeader()){failUpload("Not an ESP32-S3 application image; use OTA .bin, not merged .bin");return;}
        if(Update.write(appHeader,sizeof appHeader)!=sizeof(appHeader)){failUpload("Header write failed");return;}
      }
    }
    if(i<u.currentSize && Update.write(u.buf+i,u.currentSize-i)!=u.currentSize-i){failUpload("Flash write failed");return;}
    uploadBytes+=u.currentSize;
  } else if(u.status==UPLOAD_FILE_END){
    if(!uploadBegun||uploadError.length())return;
    if(uploadBytes!=uploadExpected||headerLen!=sizeof appHeader||u.totalSize!=uploadExpected){failUpload("Incomplete upload");return;}
    // Finish in request handler, after final multipart boundary is parsed.
    uploadOk=true;
  } else if(u.status==UPLOAD_FILE_ABORTED){failUpload("Upload aborted");uploadOk=false;}
}
void finishUpload(){
  if(!mutate()){failUpload("Not authorized");uploadOk=false;uploadSeen=false;return;}
  if(!uploadSeen||!uploadOk||!uploadBegun||uploadError.length()){
    failUpload("No complete firmware uploaded");
    server.send(400,"text/plain",uploadError);uploadSeen=false;uploadOk=false;return;
  }
  bool ok=Update.end(false);uploadBegun=false;uploadSeen=false;uploadOk=false;
  if(!ok){server.send(500,"text/plain","Image validation failed");return;}
  server.send(200,"text/plain","Verified. Rebooting into new firmware.");
  rebootPending=true;rebootAt=millis();
  Serial.println("{\"event\":\"ota_success_rebooting\"}");
}
void setup(){
  Serial.begin(115200);
  radar.setRxBufferSize(2048);radar.begin(RADAR_BAUD,SERIAL_8N1,RADAR_RX,RADAR_TX);
  pinMode(0,INPUT_PULLUP);
  bootAt=millis();
  WiFi.persistent(false);WiFi.mode(WIFI_STA);
  char n[24];snprintf(n,sizeof n,"Radar-%06lX",(unsigned long)(ESP.getEfuseMac()&0xFFFFFF)); name=n;
  prefs.begin("radar",false);
  bt.lastSetting=prefs.getChar("blelast",-1);if(bt.lastSetting<0||bt.lastSetting>1)bt.lastSetting=-1;
  adminPass=prefs.getString("admin","");
  if(adminPass.length()<12){adminPass=randomHex();prefs.putString("admin",adminPass);}
  String record=prefs.getString("wifi","");int colon=record.indexOf(':');
  if(colon>0){int len=record.substring(0,colon).toInt();if(len>0&&len<=32&&record.length()>=size_t(colon+1+len)){ssid=record.substring(colon+1,colon+1+len);wifiPass=record.substring(colon+1+len);}}
  csrf=randomHex();
  WiFi.setHostname(name.c_str());WiFi.setAutoReconnect(false);
  const char* keys[]={"X-OTA-Token","X-Firmware-Size"};server.collectHeaders(keys,2);
  server.on("/",HTTP_GET,root);
  server.on("/radar",HTTP_GET,[]{if(auth()){noCache();server.send_P(200,"text/html; charset=utf-8",RADAR_PAGE);}});
  server.on("/api/status",HTTP_GET,[]{if(auth()){noCache();server.send(200,"application/json",statusJson());}});
  server.on("/api/wifi",HTTP_POST,configWifi);
  server.on("/api/radar/bluetooth",HTTP_POST,configBluetooth);
  server.on("/api/clear-wifi",HTTP_POST,clearWifi);
  server.on("/api/ota",HTTP_POST,finishUpload,uploadData);
  server.onNotFound([](){server.send(404,"text/plain","Not found");});
  server.begin();connectSaved();info();
}
void loop(){
  while(radar.available())feed((uint8_t)radar.read());
  bluetoothTick();networkTick();server.handleClient();
  if(joinPending&&!bt.busy()&&elapsed(joinAt,1000)){joinPending=false;startAP();connectSaved();}
  if(rebootPending&&elapsed(rebootAt,1200))ESP.restart();
  if(!bootVerified&&elapsed(bootAt,10000)){
    const esp_partition_t* running=esp_ota_get_running_partition();esp_ota_img_states_t state;
    bool pending=esp_ota_get_state_partition(running,&state)==ESP_OK && state==ESP_OTA_IMG_PENDING_VERIFY;
    if(!pending)bootVerified=true;
    else if(ap||lan){if(esp_ota_mark_app_valid_cancel_rollback()==ESP_OK)bootVerified=true;}
    else if(elapsed(bootAt,120000)){
      Serial.println("{\"event\":\"ota_network_selftest_failed\"}");
      esp_ota_mark_app_invalid_rollback_and_reboot();
      bootVerified=true; // do not loop if rollback is unavailable
    }
  }
  // Log only meaningful changes; 'status' and 'info' request an explicit JSON report.
  static int previous=-2;int current=haveFrame&&!elapsed(lastFrame,2000)?status:-1;
  if(current!=previous){previous=current;Serial.println(statusJson());}
  static String cmd;
  while(Serial.available()){
    char c=Serial.read();
    if(c=='\r'||c=='\n'){cmd.trim();if(cmd=="info")info();else if(cmd=="status")Serial.println(statusJson());cmd="";}
    else if(cmd.length()<40)cmd+=c;
  }
  // No automatic repeated diagnostic logs.
  if(sampleLen==sizeof(sample))sampleLen=0;
  delay(1);
}
