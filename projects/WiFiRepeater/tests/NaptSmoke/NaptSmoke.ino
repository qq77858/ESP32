// Compile/link-only fixture; do not flash or expose this test AP.
#include <Arduino.h>
#include <WiFi.h>
#include "sdkconfig.h"
#include "esp_netif.h"
#if !CONFIG_LWIP_IP_FORWARD || !CONFIG_LWIP_IPV4_NAPT
#error Real NAPT is unavailable
#endif
void setup() {
  Serial.begin(115200);
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP("NAPT-SMOKE", "test012345");
  bool result = WiFi.AP.enableNAPT(true);
  Serial.println(result);
}
void loop() {delay(1000);}
