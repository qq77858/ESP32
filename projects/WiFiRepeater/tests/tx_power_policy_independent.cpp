#include "TxPowerPolicy.h"
#include <cassert>
#include <iostream>
using namespace wr;
int main(){
  int accepted=0;
  for(int i=-150;i<=150;++i){
    const bool allowed=i==11||i==15||i==18||i==20;
    assert(validTxPowerDbm(i)==allowed);
    assert(txPowerQuarterDbm(i)==(allowed?i*4:0));
    if(allowed)++accepted;
  }
  assert(accepted==4);
  for(int dbm:{11,15,18,20}){
    const int q=dbm*4;
    assert(classifyTxPowerReadback(dbm,true,q)==TxPowerReadback::Matched);
    assert(classifyTxPowerReadback(dbm,true,q-1)==TxPowerReadback::DriverLimited);
    assert(classifyTxPowerReadback(dbm,true,q+1)==TxPowerReadback::AboveRequested);
    assert(classifyTxPowerReadback(dbm,false,q)==TxPowerReadback::Unavailable);
  }
  assert(txPowerQuarterDbm(11)==44);
  assert(classifyTxPowerReadback(11,true,44)==TxPowerReadback::Matched);
  assert(txPowerQuarterDbm(20)==80); // not clamped by mutable previous max
  assert(classifyTxPowerReadback(20,true,44)==TxPowerReadback::DriverLimited);
  assert(classifyTxPowerReadback(20,true,80)==TxPowerReadback::Matched);
  assert(classifyTxPowerReadback(20,true,84)==TxPowerReadback::AboveRequested);
  assert(classifyTxPowerReadback(21,true,80)==TxPowerReadback::Invalid);
  // Non-physical readback values cannot be reported as a matched or limited ceiling.
  for(int raw:{-1,0,7,85,127})assert(classifyTxPowerReadback(20,true,raw)==TxPowerReadback::Unavailable);
  std::cout<<"PASS: four exact quarter-dBm options; 297 rejected values; 11->20 independent; matched/driver-limited/above-requested/no readback cases tested. Not RF measurement.\n";
}
