#include <Arduino.h>
#include <WebServer.h>
#include <WiFi.h>
#include "WrNetwork.h"
#include "Security.h"
#include "Ota.h"
#include "WebUi.h"

namespace {
WebServer server(80);
wr::Security security;
wr::Network network;
wr::Ota ota;
bool webReady = false;
String line;

// Local USB console, never an HTTP endpoint. No echo of arbitrary input.
void pollLocalConsole() {
  while (Serial.available()) {
    char ch = static_cast<char>(Serial.read());
    if (ch == '\r' || ch == '\n') {
      if (line == "info") {
        if (!webReady || !security.ready()) {
          Serial.println("{\"ready\":false}");
        } else {
          Serial.printf("{\"version\":\"1.0.0-rc5\",\"admin_user\":\"%s\",\"setup_password\":\"%s\"}\n",
                        security.adminUser().c_str(), security.setupPassword().c_str());
          Serial.println(network.statusJson());
        }
      }
      line = "";
    } else if (line.length() < 32 && ch >= 32 && ch <= 126) {
      line += ch;
    } else {
      line = "";
    }
  }
}
}

void setup() {
  Serial.begin(115200);
  if (!security.begin()) {
    Serial.println("WiFiRepeater: security initialization failed; AP and Web disabled");
    return;
  }
  if (!network.begin(security.setupPassword())) {
    Serial.println("WiFiRepeater: network initialization failed; Web disabled");
    return;
  }
  const char* keys[] = {"X-CSRF-Token", "X-OTA-Token", "X-Firmware-Size", "Accept-Encoding"};
  server.collectHeaders(keys, sizeof(keys) / sizeof(keys[0]));
  wr::registerWebRoutes(server, network, security, ota);
  server.begin();
  webReady = true;
  Serial.println(network.apReady() ? "WiFiRepeater 1.0.0-rc5: local management ready; send info over USB." : "WiFiRepeater 1.0.0-rc5: AP startup deferred; recovery will retry.");
}

void loop() {
  pollLocalConsole();
  if (webReady) {
    server.handleClient();
    ota.tick();
    if (!ota.busy()) network.tick();
  }
  delay(2);
}
