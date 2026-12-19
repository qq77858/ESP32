#include <Arduino.h>
#include <string.h>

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
uint16_t le16(const uint8_t* p) { return uint16_t(p[0]) | (uint16_t(p[1])<<8); }
void drop(size_t n) { memmove(buf,buf+n,used-n); used-=n; }
void feed(uint8_t v) {
  ++bytes;
  if(sampleLen<sizeof(sample)) sample[sampleLen++]=v;
  if(used==sizeof(buf)) { drop(1); ++rejected; }
  buf[used++]=v;
  while(used>=4) {
    if(memcmp(buf,HEAD,4)!=0) { drop(1); ++rejected; continue; }
    if(used<6) return;
    uint16_t len=le16(buf+4);
    if(len<13 || len>sizeof(buf)-10) { drop(1); ++rejected; continue; }
    size_t total=len+10;
    if(used<total) return;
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
void report() {
  const bool fresh=haveFrame && uint32_t(millis()-lastFrame)<2000;
  Serial.printf("{\"rx_pin\":%d,\"tx_pin\":%d,\"radar_baud\":%lu,\"uart_bytes\":%lu,\"valid_reports\":%lu,\"discarded_bytes\":%lu,\"connected\":%s",
      RADAR_RX,RADAR_TX,(unsigned long)RADAR_BAUD,(unsigned long)bytes,(unsigned long)frames,(unsigned long)rejected,fresh?"true":"false");
  if(fresh) {
    Serial.printf(",\"mode\":%u,\"target_status\":%u,\"present\":%s,\"moving_cm\":%u,\"moving_energy\":%u,\"static_cm\":%u,\"static_energy\":%u,\"detection_cm\":%u",
      mode,status,status<=3?(status?"true":"false"):"null",movingCm,movingEnergy,staticCm,staticEnergy,detectionCm);
  } else Serial.print(",\"present\":null");
  Serial.print(",\"raw_hex\":\"");
  for(size_t i=0;i<sampleLen;i++) Serial.printf("%s%02X",i?" ":"",sample[i]);
  Serial.println("\"}");
  sampleLen=0;
}
void setup() {
  Serial.begin(115200);
  radar.setRxBufferSize(2048);
  radar.begin(RADAR_BAUD, SERIAL_8N1, RADAR_RX, RADAR_TX);
  Serial.println("{\"firmware\":\"LD2410C-Diagnostic-v1.0.0\",\"out_connected\":false}");
}
void loop() {
  while(radar.available()) feed((uint8_t)radar.read());
  if(uint32_t(millis()-lastPrint)>=1000) { lastPrint=millis(); report(); }
  delay(1);
}
