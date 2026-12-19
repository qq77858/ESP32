#include <cassert>
#include "bt_parser.h"
int received=0; uint8_t ackCommand=0;uint16_t ackState=0;
void bluetoothAck(uint8_t cmd,uint16_t code){++received;ackCommand=cmd;ackState=code;}
void bluetoothAction(radar_bt::Action){}
int main(){
  const uint8_t frame[]={0xF4,0xF3,0xF2,0xF1,0x0D,0,2,0xAA,3,0x1E,0,0x64,0x1E,0,0x64,0,0,0x55,0,0xF8,0xF7,0xF6,0xF5};
  uint8_t ack[]={0xFD,0xFC,0xFB,0xFA,4,0,0xA4,1,0,0,4,3,2,1};
  for(auto x:frame)feed(x);
  for(auto x:ack)feed(x);
  assert(frames==1&&received==1&&ackCommand==0xA4&&ackState==0&&movingCm==30&&staticCm==30);
  ack[13]=0;for(auto x:ack)feed(x);
  for(auto x:frame)feed(x);
  assert(frames==2&&received==1&&used==0);
  puts("PASS interleaved radar data + ACK, bad frame recovery");
}
