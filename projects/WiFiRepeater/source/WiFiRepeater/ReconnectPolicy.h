#pragma once
#include <stdint.h>

namespace wr {
// Pure scheduler used by the actual Network state machine. All delays are
// below half the uint32_t range so Arduino millis rollover is safe.
class ReconnectPolicy {
public:
  static constexpr uint32_t kSettleMs=500;
  static constexpr uint32_t kAttemptMs=15000;
  static constexpr uint32_t kScanMs=18000;
  static constexpr uint32_t kScanCacheMs=15000;
  static bool due(uint32_t now,uint32_t target) {
    return static_cast<int32_t>(now-target)>=0;
  }
  static bool canScan(bool apReady,bool connecting,bool scanning,bool configPending,
                      bool quiet) {
    return apReady&&!connecting&&!scanning&&!configPending&&quiet;
  }
  bool ready(uint32_t now) const {return due(now,retryAt_);}
  uint32_t remaining(uint32_t now) const {return ready(now)?0:retryAt_-now;}
  uint8_t cursor() const {return cursor_;}
  void reset(uint32_t now,uint8_t selected=0,uint32_t delay=0) {
    cursor_=selected;attempted_=0;sweeps_=0;retryAt_=now+delay;
  }
  void defer(uint32_t now,uint32_t delay) {retryAt_=now+delay;}
  void success() {attempted_=0;sweeps_=0;}
  // A formerly working uplink has now disappeared. Start a new sweep;
  // otherwise an old penalty could delay roaming into a known network.
  void lost(uint32_t now,uint8_t count) {
    reset(now,count?uint8_t((cursor_+1)%count):0,kSettleMs);
  }
  void failure(uint32_t now,uint8_t count) {
    if(!count){reset(now);return;}
    if(cursor_>=count)cursor_=0;
    attempted_|=uint8_t(1u<<cursor_);
    for(uint8_t step=1;step<=count;++step){
      uint8_t next=uint8_t((cursor_+step)%count);
      if(!(attempted_&(1u<<next))){
        cursor_=next;defer(now,kSettleMs);return;
      }
    }
    // Back off only after all saved profiles have actually been attempted.
    // 3, 6, 12, then 15 seconds; never 96s after one missing AP.
    uint32_t delay=3000UL<<sweeps_;
    if(delay>15000)delay=15000;
    if(sweeps_<3)++sweeps_;
    attempted_=0;cursor_=uint8_t((cursor_+1)%count);
    defer(now,delay);
  }
  // Called on a fresh successful scan before any association, using RSSI
  // only for saved SSIDs. INT32_MIN represents not seen (hidden networks
  // still get their full ordinary connection attempt).
  void preferVisible(const int32_t* rssi,uint8_t count) {
    int32_t best=INT32_MIN;
    for(uint8_t i=0;i<count;++i){
      if(!(attempted_&(1u<<i))&&rssi[i]>best){cursor_=i;best=rssi[i];}
    }
  }
private:
  uint8_t cursor_=0,attempted_=0,sweeps_=0;
  uint32_t retryAt_=0;
};
}
