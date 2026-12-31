#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>
namespace wr {
class Network {
public:
  bool begin(const String& defaultApPassword);
  void tick();
  String statusJson();
  String scanJson();
  String profilesJson();
  String clientsJson();
  bool apReady();
  bool upsertProfile(const String& ssid,const String& password);
  bool removeProfile(const String& ssid);
  bool setAp(const String& ssid,const String& password);
  bool setTxPower(int dbm);
  bool apConfigStored() const { return storageReady_; }
  String apSsid();
  bool naptActive();
private:
  static constexpr unsigned kProfiles=4;
  struct Profile { char ssid[33]; char password[64]; };
  struct Config { uint32_t magic; uint8_t count; char apSsid[33]; char apPassword[64]; Profile profiles[kProfiles]; };
  Config cfg_{};
  Preferences prefs_;
  int txPowerRequestedDbm_=-1;
  bool txPowerPending_=false, txCountryKnown_=false;
  char txCountry_[3]{};
  uint8_t txCountryStart_=0,txCountryChannels_=0;
  int txCountryPolicy_=-1;
  uint32_t txPowerPollAt_=0,txPowerRetryAt_=0;
  String txPowerError_;
  void scheduleTxPower(uint32_t);
  void tickTxPower(uint32_t);
  bool storageReady_=false, apStarted_=false, apPending_=false, profilesPending_=false;
  bool connecting_=false, hadLan_=false, nat_=false, natUnknown_=false, conflict_=false, dnsReady_=false;
  bool scanned_=false, scanning_=false, leaseRenew_=false;
  uint8_t cursor_=0, failures_=0;
  uint32_t apDue_=0, profilesDue_=0, retryAt_=0, startedAt_=0, apRetryAt_=0, scanAt_=0, routeRetryAt_=0;
  IPAddress apIp_{192,168,4,1}, lastIp_, lastMask_, lastGateway_, lastDns_;
  String error_, scanError_, scanCache_="[]";
  bool save(const Config&);
  bool startAp();
  bool configureApIp(IPAddress);
  void startStation(uint32_t);
  void stopStation();
  void retryStation(uint32_t,const char*);
  bool disableNat();
  bool configureDns(IPAddress);
  void updateScan(uint32_t);
  bool connected();
};
}
