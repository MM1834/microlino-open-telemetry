#pragma once

#include <Arduino.h>

enum class LiteCanProfile : uint8_t { V1, V2 };

struct LiteConfiguration {
    String wifiSsid;
    String wifiPassword;
    String wifi2Ssid;
    String wifi2Password;
    String adminPassword;
    String setupPassword;
    bool abrpEnabled = false;
    String abrpApiKey;
    String abrpUserToken;
    bool motCloudEnabled = false;
    LiteCanProfile canProfile = LiteCanProfile::V1;
    bool otaEnabled = false;
    uint32_t publishIntervalMs = 5000;
};

extern LiteConfiguration liteConfig;

void liteConfigLoad();
bool liteConfigSetWifi(const String &ssid, const String &password);
bool liteConfigSetWifi2(const String &ssid, const String &password);
void liteConfigClearWifi();
void liteConfigClearWifi2();
bool liteConfigSetAbrpCredentials(const String &apiKey, const String &token);
void liteConfigSetAbrpEnabled(bool enabled);
void liteConfigSetMotCloudEnabled(bool enabled);
void liteConfigSetCanProfile(LiteCanProfile profile);
void liteConfigClearAbrp();
void liteConfigSave();
bool liteConfigAdminConfigured();
bool liteConfigSetAdminPassword(const String &password);
String liteConfigRecoverAdminPassword();
const char *liteConfigCanProfileName();
