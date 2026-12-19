#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace radar_bt {
static constexpr uint8_t CommandHead[]={0xFD,0xFC,0xFB,0xFA};
static constexpr uint8_t CommandTail[]={0x04,0x03,0x02,0x01};
enum Action { Nothing, Enter, Set, Restart, Exit };
enum Phase { Idle, Entering, Setting, Restarting, Resuming, Cleaning };
enum Result { Unset, Pending, Succeeded, Failed };
// Returns number of bytes, 12 or 14; caller provides 14-byte buffer.
inline size_t encode(Action a,bool enabled,uint8_t* out){
  uint8_t cmd=0;bool withValue=false;uint8_t val=0;
  switch(a){case Enter:cmd=0xFF;withValue=true;val=1;break;case Set:cmd=0xA4;withValue=true;val=enabled?1:0;break;case Restart:cmd=0xA3;break;case Exit:cmd=0xFE;break;default:return 0;}
  memcpy(out,CommandHead,4);out[4]=withValue?4:2;out[5]=0;out[6]=cmd;out[7]=0;
  if(withValue){out[8]=val;out[9]=0;}
  memcpy(out+(withValue?10:8),CommandTail,4);return withValue?14:12;
}
inline bool decodeAck(const uint8_t* p,size_t n,uint8_t& cmd,uint16_t& state){
  if(n<14||memcmp(p,CommandHead,4)||memcmp(p+n-4,CommandTail,4))return false;
  uint16_t len=uint16_t(p[4])|(uint16_t(p[5])<<8);
  if(len<4||size_t(len)+10!=n||p[7]!=1)return false;
  cmd=p[6];state=uint16_t(p[8])|(uint16_t(p[9])<<8);return true;
}
struct Controller {
  Phase phase=Idle; Result result=Unset;
  int8_t lastSetting=-1; // last confirmed write, never a device-state readback
  bool desired=false;
  const char* error="";
  uint32_t phaseAt=0, reportBase=0;
  bool busy() const {return phase!=Idle;}
  Action start(uint32_t now,bool enabled){
    if(busy())return Nothing;
    desired=enabled;result=Pending;error="";phase=Entering;phaseAt=now;return Enter;
  }
  Action fail(uint32_t now,const char* reason){
    error=reason;phase=Cleaning;phaseAt=now;return Exit;
  }
  Action ack(uint32_t now,uint8_t command,uint16_t code,uint32_t frames){
    if(phase==Entering&&command==0xFF){
      if(code)return fail(now,"enter_rejected");
      phase=Setting;phaseAt=now;return Set;
    }
    if(phase==Setting&&command==0xA4){
      if(code)return fail(now,"bluetooth_rejected");
      phase=Restarting;phaseAt=now;return Restart;
    }
    if(phase==Restarting&&command==0xA3){
      if(code)return fail(now,"restart_rejected");
      phase=Resuming;phaseAt=now;reportBase=frames;return Nothing;
    }
    if(phase==Cleaning&&command==0xFE){phase=Idle;result=Failed;}
    return Nothing;
  }
  Action tick(uint32_t now,uint32_t frames){
    const uint32_t dt=uint32_t(now-phaseAt);
    switch(phase){
      case Entering:if(dt>=1500)return fail(now,"enter_timeout");break;
      case Setting:if(dt>=1500)return fail(now,"bluetooth_timeout");break;
      case Restarting:if(dt>=2500)return fail(now,"restart_timeout");break;
      case Resuming:
        // Ignore immediately buffered reports during the first 300ms after restart ACK.
        if(dt<300){reportBase=frames;break;}
        if(frames!=reportBase){lastSetting=desired?1:0;phase=Idle;result=Succeeded;}
        else if(dt>=8000)return fail(now,"report_timeout");
        break;
      case Cleaning:if(dt>=1500){phase=Idle;result=Failed;}break;
      default:break;
    }
    return Nothing;
  }
};
}
