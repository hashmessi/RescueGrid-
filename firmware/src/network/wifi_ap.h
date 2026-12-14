#pragma once

#include <DNSServer.h>
#include <IPAddress.h>
#include <cstdint>

class WifiApManager {
public:
    bool begin();
    void processDns();
    uint8_t getConnectedClients() const;
    IPAddress getApIp() const;

private:
    DNSServer dnsServer_;
    bool started_ = false;
};
