#include <cassert>
#include <iostream>
#include "../source/LD2410C_OTA_112/RadarBluetooth.h"
using namespace radar_bt;
int main(){
  uint8_t b[14];const uint8_t enable[]={0xFD,0xFC,0xFB,0xFA,4,0,0xA4,0,1,0,4,3,2,1};
  assert(encode(Set,true,b)==14&&!memcmp(b,enable,14));
  assert(encode(Set,false,b)==14&&b[8]==0&&b[9]==0);
  assert(encode(Enter,true,b)==14&&b[6]==0xFF&&b[8]==1);
  assert(encode(Restart,true,b)==12&&b[6]==0xA3&&b[8]==4);
  assert(encode(Exit,true,b)==12&&b[6]==0xFE);
  uint8_t ack[]={0xFD,0xFC,0xFB,0xFA,4,0,0xA4,1,0,0,4,3,2,1};
  uint8_t cmd;uint16_t state;
  assert(decodeAck(ack,sizeof ack,cmd,state)&&cmd==0xA4&&state==0);
  ack[8]=1;assert(decodeAck(ack,sizeof ack,cmd,state)&&state==1);
  ack[13]=0;assert(!decodeAck(ack,sizeof ack,cmd,state));
  Controller c;
  assert(c.start(0,false)==Enter&&c.busy());
  assert(c.start(1,true)==Nothing);
  assert(c.ack(10,0xA4,0,1)==Nothing&&c.phase==Entering);
  assert(c.ack(20,0xFF,0,1)==Set);
  assert(c.ack(40,0xA4,0,1)==Restart);
  assert(c.ack(70,0xA3,0,3)==Nothing&&c.phase==Resuming);
  c.tick(100,4);assert(c.result==Pending);c.tick(370,4);assert(c.result==Pending);
  c.tick(400,5);assert(c.result==Succeeded&&c.lastSetting==0&&!c.busy());
  assert(c.start(500,true)==Enter);
  assert(c.tick(2000,5)==Exit&&c.phase==Cleaning);c.tick(3500,5);assert(c.result==Failed);
  c.start(4000,true);c.ack(4010,0xFF,0,5);assert(c.ack(4020,0xA4,1,5)==Exit);
  assert(c.ack(4030,0xFE,0,5)==Nothing&&c.result==Failed);
  c.start(5000,true);c.ack(5010,0xFF,0,5);c.ack(5020,0xA4,0,5);c.ack(5030,0xA3,0,5);
  assert(c.tick(13030,5)==Exit);c.tick(14530,5);assert(c.result==Failed);
  Controller w;w.start(0xfffffff0u,true);assert(w.tick(1484,0)==Exit);
  std::cout<<"PASS command bytes, ACK validation, wrong ACK, success after restart report, rejection, timeout, cleanup, concurrent lock, timer wrap\n";
}
