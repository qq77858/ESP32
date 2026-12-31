#pragma once
#include <cstdint>
namespace wr {
enum class TxPowerReadback { Invalid, Unavailable, AboveRequested, Matched, DriverLimited };
inline bool validTxPowerDbm(int dbm){return dbm==11||dbm==15||dbm==18||dbm==20;}
inline int8_t txPowerQuarterDbm(int dbm){return validTxPowerDbm(dbm)?static_cast<int8_t>(dbm*4):int8_t(0);}
inline bool validTxPowerReadbackQuarter(int q){return q>=8&&q<=84;}
inline TxPowerReadback classifyTxPowerReadback(int dbm,bool ok,int rawQuarterDbm){
  if(!validTxPowerDbm(dbm))return TxPowerReadback::Invalid;
  if(!ok||!validTxPowerReadbackQuarter(rawQuarterDbm))return TxPowerReadback::Unavailable;
  int target=txPowerQuarterDbm(dbm);
  if(rawQuarterDbm>target)return TxPowerReadback::AboveRequested;
  if(rawQuarterDbm<target)return TxPowerReadback::DriverLimited;
  return TxPowerReadback::Matched;
}
}
