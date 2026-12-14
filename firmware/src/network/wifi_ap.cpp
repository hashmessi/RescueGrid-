#include "wifi_ap.h"

#include <Arduino.h>
#include <WiFi.h>
#include "../config.h"

bool WifiApManager::begin() {
    WiFi.mode(WIFI_AP);

    IPAddress apIp(
        RescueGridConfig::AP_IP_OCTETS[0],
        RescueGridConfig::AP_IP_OCTETS[1],
        RescueGridConfig::AP_IP_OCTETS[2],
        RescueGridConfig::AP_IP_OCTETS[3]
    );
    IPAddress subnet(
        RescueGridConfig::AP_SUBNET_OCTETS[0],
        RescueGridConfig::AP_SUBNET_OCTETS[1],
        RescueGridConfig::AP_SUBNET_OCTETS[2],
        RescueGridConfig::AP_SUBNET_OCTETS[3]
    );

    if (!WiFi.softAPConfig(apIp, apIp, subnet)) {
        Serial.println("[WIFI] Failed to configure SoftAP IP");
        return false;
    }

    if (!WiFi.softAP(
            RescueGridConfig::AP_SSID,
            RescueGridConfig::AP_PASS,
            RescueGridConfig::AP_CHANNEL,
            0,
            RescueGridConfig::AP_MAX_CONNECTIONS)) {
        Serial.println("[WIFI] Failed to start SoftAP");
        return false;
    }

    dnsServer_.setErrorReplyCode(DNSReplyCode::NoError);
    if (!dnsServer_.start(RescueGridConfig::DNS_PORT, "*", apIp)) {
        Serial.println("[DNS] Failed to start captive DNS server");
        return false;
    }

    started_ = true;
    Serial.printf(
        "[WIFI] SoftAP '%s' active at %s (max_clients=%u)\n",
        RescueGridConfig::AP_SSID,
        WiFi.softAPIP().toString().c_str(),
        RescueGridConfig::AP_MAX_CONNECTIONS
    );
    return true;
}

void WifiApManager::processDns() {
    if (started_) {
        dnsServer_.processNextRequest();
    }
}

uint8_t WifiApManager::getConnectedClients() const {
    return WiFi.softAPgetStationNum();
}

IPAddress WifiApManager::getApIp() const {
    return WiFi.softAPIP();
}
