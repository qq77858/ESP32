#pragma once
#include "Arduino.h"
namespace wr {
class Network {
public:
  int saves=0,connects=0,removes=0,apChanges=0,scans=0,clientsQueries=0,powerChanges=0,lastDbm=0;
  bool result=true;String name,pass;
  String statusJson(){return "{\"lan\":true}";}
  String clientsJson(){++clientsQueries;return "{\"available\":true,\"ipAvailable\":false,\"count\":1,\"clients\":[{\"mac\":\"12:34:56:78:9a:bc\",\"rssi\":-50,\"ip\":null}],\"error\":\"\"}";}
  String profilesJson(){return "{\"profiles\":[]}";}
  String scanJson(){++scans;return "{\"scanning\":false,\"networks\":[]}";}
  bool upsertProfile(const String& s,const String& p){name=s;pass=p;++saves;return result;}
  bool connectProfile(const String& s){name=s;++connects;return result;}
  bool removeProfile(const String& s){name=s;++removes;return result;}
  bool apStored=true;
  bool apConfigStored() const{return apStored;}
  bool setTxPower(int dbm){lastDbm=dbm;++powerChanges;return result;}
  bool setAp(const String& s,const String& p){name=s;pass=p;++apChanges;return result;}
};
}
