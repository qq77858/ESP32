#include "ReconnectPolicy.h"
#include <cassert>
#include <cstdio>

using wr::ReconnectPolicy;
int main(){
  ReconnectPolicy policy;
  policy.reset(100);
  assert(policy.ready(100)&&policy.cursor()==0);
  // The first saved AP is absent, the second exists. No old 6->96s
  // exponential outage between the two candidates.
  policy.failure(15100,2);
  assert(policy.cursor()==1&&policy.remaining(15100)==500);
  assert(!policy.ready(15599)&&policy.ready(15600));
  policy.success();
  policy.lost(16000,2);
  assert(policy.cursor()==0&&policy.remaining(16000)==500);
  const int32_t onlySecond[]={INT32_MIN,-83};
  policy.preferVisible(onlySecond,2);
  assert(policy.cursor()==1);
  // A saved SSID missing from the scan (e.g. hidden) remains reachable.
  policy.failure(16500,2);
  assert(policy.cursor()==0&&policy.remaining(16500)==500);
  policy.failure(32000,2);
  assert(policy.remaining(32000)==3000);
  // Repeated full sweeps back off, then cap at 15 seconds.
  uint32_t now=35000;
  const uint32_t delays[]={6000,12000,15000,15000};
  for(uint32_t delay:delays){
    uint8_t prev=policy.cursor();
    policy.failure(now,2);
    assert(policy.cursor()!=prev&&policy.remaining(now)==500);
    now+=500;policy.failure(now,2);
    assert(policy.remaining(now)==delay);
    now+=delay;
  }
  policy.success();
  policy.lost(now,2);
  assert(policy.remaining(now)==500);
  // Explicit manual selection starts exactly selected slot without
  // modifying storage and still falls back across *all* saved entries.
  policy.reset(5000,2,500);
  assert(policy.cursor()==2&&!policy.ready(5499));
  const int32_t allVisible[]={-90,-42,-35,-67};
  policy.failure(5500,4);
  assert(policy.cursor()==3);
  policy.preferVisible(allVisible,4); // slot2 already failed; never select again this sweep
  assert(policy.cursor()==1);
  policy.failure(6000,4);
  assert(policy.cursor()==3);
  policy.failure(6500,4);
  assert(policy.cursor()==0);
  policy.failure(7000,4);
  assert(policy.remaining(7000)==3000&&policy.cursor()==1);
  // Scan results can be empty, and never erase/reorder hidden profiles.
  const int32_t unseen[]={INT32_MIN,INT32_MIN,INT32_MIN,INT32_MIN};
  policy.preferVisible(unseen,4);assert(policy.cursor()==1);
  // Single profile retries retain bounded full-sweep delay.
  policy.reset(1000);policy.failure(1000,1);
  assert(policy.cursor()==0&&policy.remaining(1000)==3000);
  policy.reset(1000,3);policy.failure(1000,0);
  assert(policy.cursor()==0&&policy.ready(1000));
  // Real millis wrap for inter-profile and full-sweep retry.
  policy.reset(UINT32_MAX-200,0);policy.failure(UINT32_MAX-100,2);
  assert(policy.remaining(UINT32_MAX-100)==500);
  assert(!policy.ready(398)&&policy.ready(399));
  policy.failure(400,2);assert(policy.remaining(400)==3000);
  policy.reset(UINT32_MAX-1000,0);policy.failure(UINT32_MAX-1000,1);
  assert(!policy.ready(1998)&&policy.ready(1999));
  // API scans are coalesced/deferred through the real scheduler gate.
  assert(ReconnectPolicy::canScan(true,false,false,false,true));
  assert(!ReconnectPolicy::canScan(false,false,false,false,true));
  assert(!ReconnectPolicy::canScan(true,true,false,false,true));
  assert(!ReconnectPolicy::canScan(true,false,true,false,true));
  assert(!ReconnectPolicy::canScan(true,false,false,true,true));
  assert(!ReconnectPolicy::canScan(true,false,false,false,false));
  std::puts("PASS reconnect policy: complete saved-profile sweeps, visible-only ranking with hidden fallback, bounded backoff, selection, rollover, scan arbitration");
}
