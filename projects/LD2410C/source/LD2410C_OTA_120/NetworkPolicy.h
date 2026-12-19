#pragma once
#include <stdint.h>

// Side-effect-free timing policy; actual Wi-Fi calls are performed by the caller.
struct NetworkPolicy {
  static constexpr uint32_t FAIL_MS=60000, RETRY_MS=20000, AP_RETRY_MS=60000,
    STABLE_MS=90000, MIN_AP_MS=120000, REOPEN_COOLDOWN_MS=120000,
    IDLE_CLIENT_MS=20000, CLIENT_GRACE_MS=300000, AP_START_RETRY_MS=15000;
  bool configured=false, online=false, apActive=false, closedBefore=false, apAttempted=false;
  uint8_t attempts=0;
  uint32_t offlineAt=0, onlineAt=0, lastAttempt=0, openedAt=0,
    closedAt=0, lastClientAt=0, lastAPAttempt=0;
  static bool due(uint32_t now,uint32_t since,uint32_t ms){return uint32_t(now-since)>=ms;}
  void resetConnection(uint32_t now,bool hasCredentials){
    configured=hasCredentials; online=false;offlineAt=now;onlineAt=now;
    attempts=0;lastAttempt=now;
  }
  void observe(uint32_t now,bool connected){
    if(online==connected)return;
    online=connected;
    if(online){onlineAt=now;attempts=0;}
    else{offlineAt=now;attempts=0;lastAttempt=now;}
  }
  void markAttempt(uint32_t now){lastAttempt=now;if(attempts<255)++attempts;}
  bool wantRetry(uint32_t now,bool apClients)const{
    return configured&&!online&&(!attempts||due(now,lastAttempt,apClients?AP_RETRY_MS:RETRY_MS));
  }
  void markAPAttempt(uint32_t now){apAttempted=true;lastAPAttempt=now;}
  bool wantOpen(uint32_t now,bool manual=false)const{
    if(apActive||(apAttempted&&!due(now,lastAPAttempt,AP_START_RETRY_MS)))return false;
    if(manual||!configured)return true;
    return !online&&due(now,offlineAt,FAIL_MS)&&attempts>=3&&
      (!closedBefore||due(now,closedAt,REOPEN_COOLDOWN_MS));
  }
  void markOpened(uint32_t now){apActive=true;openedAt=now;lastClientAt=now;}
  void markClosed(uint32_t now){apActive=false;closedBefore=true;closedAt=now;}
  void observeClients(uint32_t now,bool clients){if(clients)lastClientAt=now;}
  bool wantClose(uint32_t now,bool manual,bool busy)const{
    return apActive&&configured&&online&&!manual&&!busy&&
      due(now,onlineAt,STABLE_MS)&&due(now,openedAt,MIN_AP_MS)&&
      (due(now,lastClientAt,IDLE_CLIENT_MS)||due(now,onlineAt,CLIENT_GRACE_MS));
  }
};
