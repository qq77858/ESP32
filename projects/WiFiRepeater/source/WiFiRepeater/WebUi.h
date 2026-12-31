#pragma once
#include <WebServer.h>

namespace wr {
class Network;
class Security;
class Ota;

// Registers the authenticated administration API and calls ota.registerRoutes() once.
// Main must collect the Security and OTA headers before starting the server.
void registerWebRoutes(WebServer& server, Network& network, Security& security, Ota& ota);
}
