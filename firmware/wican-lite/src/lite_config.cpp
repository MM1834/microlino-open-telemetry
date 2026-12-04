#include "lite_config.h"

#include <Preferences.h>
#include "web/local_web_security.h"

LiteConfiguration liteConfig;

namespace {
Preferences preferences;

void begin(bool readOnly) { preferences.begin("motlite", readOnly); }

bool validAdminPassword(const String &password)
{
    if (password.length() < 12 || password.length() > 63) return false;
    for (size_t i = 0; i < password.length(); ++i) {
        const uint8_t c = static_cast<uint8_t>(password[i]);
        if (c < 32 || c > 126) return false;
    }
    return true;
}

bool validWifiPassword(const String &password)
{
    return password.isEmpty() || (password.length() >= 8 && password.length() <= 63);
}
}

void liteConfigLoad()
{
    begin(true);
    liteConfig.wifiSsid = preferences.getString("wifiSsid", "");
    liteConfig.wifiPassword = preferences.getString("wifiPass", "");
    liteConfig.wifi2Ssid = preferences.getString("wifi2Ssid", "");
    liteConfig.wifi2Password = preferences.getString("wifi2Pass", "");
    liteConfig.adminPassword = preferences.getString("adminPass", "");
    liteConfig.setupPassword = preferences.getString("setupPass", "");
    liteConfig.abrpEnabled = preferences.getBool("abrpEn", false);
    liteConfig.abrpApiKey = preferences.getString("abrpKey", "");
    liteConfig.abrpUserToken = preferences.getString("abrpToken", "");
    liteConfig.motCloudEnabled = preferences.getBool("cloudEn", false);
    liteConfig.canProfile = preferences.getString("canProf", "v1") == "v2"
        ? LiteCanProfile::V2 : LiteCanProfile::V1;
    liteConfig.otaEnabled = preferences.getBool("otaEn", false);
    liteConfig.publishIntervalMs = preferences.getUInt("publishMs", 5000);
    preferences.end();
    if (liteConfig.setupPassword.length() < 12) {
        liteConfig.setupPassword = LocalWebSecurity::generateRecoveryPassword();
        begin(false);
        preferences.putString("setupPass", liteConfig.setupPassword);
        preferences.end();
    }
}

bool liteConfigSetWifi(const String &ssid, const String &password)
{
    if (ssid.isEmpty() || ssid.length() > 32 || !validWifiPassword(password)) return false;
    liteConfig.wifiSsid = ssid;
    liteConfig.wifiPassword = password;
    begin(false);
    preferences.putString("wifiSsid", ssid);
    preferences.putString("wifiPass", password);
    preferences.end();
    return true;
}

bool liteConfigSetWifi2(const String &ssid, const String &password)
{
    if (ssid.isEmpty() || ssid.length() > 32 || !validWifiPassword(password)) return false;
    liteConfig.wifi2Ssid = ssid;
    liteConfig.wifi2Password = password;
    begin(false);
    preferences.putString("wifi2Ssid", ssid);
    preferences.putString("wifi2Pass", password);
    preferences.end();
    return true;
}

void liteConfigClearWifi()
{
    liteConfig.wifiSsid = "";
    liteConfig.wifiPassword = "";
    begin(false); preferences.remove("wifiSsid"); preferences.remove("wifiPass"); preferences.end();
}

void liteConfigClearWifi2()
{
    liteConfig.wifi2Ssid = "";
    liteConfig.wifi2Password = "";
    begin(false); preferences.remove("wifi2Ssid"); preferences.remove("wifi2Pass"); preferences.end();
}

bool liteConfigSetAbrpCredentials(const String &apiKey, const String &token)
{
    if (apiKey.isEmpty() || token.isEmpty()) return false;
    liteConfig.abrpApiKey = apiKey;
    liteConfig.abrpUserToken = token;
    begin(false);
    preferences.putString("abrpKey", apiKey);
    preferences.putString("abrpToken", token);
    preferences.end();
    return true;
}

void liteConfigSetAbrpEnabled(bool enabled)
{
    liteConfig.abrpEnabled = enabled;
    begin(false); preferences.putBool("abrpEn", enabled); preferences.end();
}

void liteConfigSetMotCloudEnabled(bool enabled)
{
    liteConfig.motCloudEnabled = enabled;
    begin(false); preferences.putBool("cloudEn", enabled); preferences.end();
}

void liteConfigSetCanProfile(LiteCanProfile profile)
{
    liteConfig.canProfile = profile;
    begin(false);
    preferences.putString("canProf", profile == LiteCanProfile::V2 ? "v2" : "v1");
    preferences.end();
}

const char *liteConfigCanProfileName()
{
    return liteConfig.canProfile == LiteCanProfile::V2 ? "v2" : "v1";
}

void liteConfigClearAbrp()
{
    liteConfig.abrpEnabled = false;
    liteConfig.abrpApiKey = "";
    liteConfig.abrpUserToken = "";
    begin(false);
    preferences.putBool("abrpEn", false);
    preferences.remove("abrpKey");
    preferences.remove("abrpToken");
    preferences.end();
}

void liteConfigSave()
{
    begin(false);
    preferences.putString("wifiSsid", liteConfig.wifiSsid);
    preferences.putString("wifiPass", liteConfig.wifiPassword);
    preferences.putString("wifi2Ssid", liteConfig.wifi2Ssid);
    preferences.putString("wifi2Pass", liteConfig.wifi2Password);
    preferences.putString("adminPass", liteConfig.adminPassword);
    preferences.putString("setupPass", liteConfig.setupPassword);
    preferences.putBool("abrpEn", liteConfig.abrpEnabled);
    preferences.putString("abrpKey", liteConfig.abrpApiKey);
    preferences.putString("abrpToken", liteConfig.abrpUserToken);
    preferences.putBool("cloudEn", liteConfig.motCloudEnabled);
    preferences.putString("canProf", liteConfig.canProfile == LiteCanProfile::V2 ? "v2" : "v1");
    preferences.putBool("otaEn", liteConfig.otaEnabled);
    preferences.putUInt("publishMs", liteConfig.publishIntervalMs);
    preferences.end();
}

bool liteConfigAdminConfigured() { return validAdminPassword(liteConfig.adminPassword); }

bool liteConfigSetAdminPassword(const String &value)
{
    String password = value;
    password.trim();
    if (!validAdminPassword(password)) return false;
    liteConfig.adminPassword = password;
    begin(false); preferences.putString("adminPass", password); preferences.end();
    return true;
}

String liteConfigRecoverAdminPassword()
{
    const String password = LocalWebSecurity::generateRecoveryPassword();
    liteConfigSetAdminPassword(password);
    return password;
}
