#include "TxPowerPolicy.h"
#include <cassert>
#include <cstdio>
using namespace wr;
int main(){
 for(int n=-100;n<=100;++n){bool allowed=n==11||n==15||n==18||n==20;assert(validTxPowerDbm(n)==allowed);assert(txPowerQuarterDbm(n)==(allowed?n*4:0));}
 assert(classifyTxPowerReadback(21,true,80)==TxPowerReadback::Invalid);
 assert(classifyTxPowerReadback(15,false,60)==TxPowerReadback::Unavailable);
 assert(classifyTxPowerReadback(15,true,0)==TxPowerReadback::Unavailable);
 assert(classifyTxPowerReadback(15,true,85)==TxPowerReadback::Unavailable);
 assert(classifyTxPowerReadback(11,true,44)==TxPowerReadback::Matched);
 assert(classifyTxPowerReadback(20,true,44)==TxPowerReadback::DriverLimited);
 assert(txPowerQuarterDbm(20)==80);
 assert(classifyTxPowerReadback(20,true,80)==TxPowerReadback::Matched);
 assert(classifyTxPowerReadback(11,true,60)==TxPowerReadback::AboveRequested);
 assert(classifyTxPowerReadback(20,true,72)==TxPowerReadback::DriverLimited);
 std::puts("PASS tx power policy: only four presets, quarter dBm, 11-to-20, lower readback, above-request rejection, unavailable");
}
