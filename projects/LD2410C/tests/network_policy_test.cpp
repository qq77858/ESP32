#include <cassert>
#include <iostream>
#include "../source/LD2410C_OTA_111/NetworkPolicy.h"

static void attempts(NetworkPolicy& p,uint32_t base){
  p.markAttempt(base);assert(!p.wantRetry(base+19999,false));
  assert(p.wantRetry(base+20000,false));p.markAttempt(base+20000);p.markAttempt(base+40000);
}
int main(){
  NetworkPolicy first;first.resetConnection(0,false);assert(first.wantOpen(0));
  first.markAPAttempt(0);assert(!first.wantOpen(14999));assert(first.wantOpen(15000));first.markOpened(15000);assert(!first.wantOpen(99999));
  NetworkPolicy p;p.resetConnection(0,true);attempts(p,0);assert(!p.wantOpen(59999));assert(p.wantOpen(60000));p.markAPAttempt(60000);p.markOpened(60000);
  p.observe(70000,true);assert(!p.wantClose(159999,false,false));assert(!p.wantClose(179999,false,false));assert(p.wantClose(180000,false,false));
  p.observeClients(179999,true);assert(!p.wantClose(180000,false,false));assert(!p.wantClose(200000,false,true));
  p.observe(190000,false);assert(!p.wantClose(350000,false,false));p.observe(200000,true);
  p.observeClients(499999,true);assert(!p.wantClose(499999,false,false));assert(p.wantClose(500000,false,false));assert(!p.wantClose(500000,true,false));assert(!p.wantClose(500000,false,true));
  p.markClosed(500000);p.observe(510000,false);attempts(p,510000);assert(!p.wantOpen(570000));assert(p.wantOpen(620000));
  NetworkPolicy stable;stable.resetConnection(0,true);stable.markAttempt(0);stable.observe(5000,true);stable.observe(10000,false);stable.markAttempt(10000);stable.observe(12000,true);assert(!stable.wantOpen(100000));
  NetworkPolicy active;active.resetConnection(0,true);active.markAttempt(0);assert(!active.wantRetry(59999,true));assert(active.wantRetry(60000,true));
  NetworkPolicy wrap;uint32_t t=0xfffffff0u;wrap.resetConnection(t,true);attempts(wrap,t);assert(wrap.wantOpen(t+60000));
  std::cout<<"PASS: first setup, AP start throttle, fail threshold, retry interval, cooldown, transient outage, stable close, client grace, busy/manual lock, rollover\n";
}
