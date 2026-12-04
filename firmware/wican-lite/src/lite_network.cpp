#include "lite_network.h"

#include <ESPmDNS.h>
#include <WiFi.h>
#include <time.h>

#include "lite_config.h"
#include "system/device_id.h"

namespace {
enum class WifiProfile : uint8_t { NONE, HOME, MOBILE };

constexpr uint32_t CONNECT_TIMEOUT_MS = 15000;
constexpr uint32_t RETRY_INTERVAL_MS = 30000;
constexpr uint32_t STABLE_INTERVAL_MS = 10000;

WifiProfile targetProfile = WifiProfile::NONE;
WifiProfile activeProfile = WifiProfile::NONE;
uint32_t attemptStartedMs = 0;
uint32_t connectedSinceMs = 0;
uint32_t nextRetryMs = 0;
bool attempting = false;
bool apActive = false;
bool mdnsStarted = false;
bool previouslyOnline = false;
String reason = "startup";

bool stationOnline()
{
    return WiFi.status() == WL_CONNECTED && WiFi.localIP() != IPAddress(0, 0, 0, 0);
}

bool configured(WifiProfile profile)
{
    return profile == WifiProfile::HOME ? !liteConfig.wifiSsid.isEmpty() :
           profile == WifiProfile::MOBILE ? !liteConfig.wifi2Ssid.isEmpty() : false;
}

const String &ssid(WifiProfile profile)
{
    return profile == WifiProfile::HOME ? liteConfig.wifiSsid : liteConfig.wifi2Ssid;
}

const String &password(WifiProfile profile)
{
    return profile == WifiProfile::HOME ? liteConfig.wifiPassword : liteConfig.wifi2Password;
}

const char *profileName(WifiProfile profile)
{
    if (profile == WifiProfile::HOME) return "home";
    if (profile == WifiProfile::MOBILE) return "mobile";
    return "none";
}

String apPassword()
{
    return liteConfigAdminConfigured() ? liteConfig.adminPassword : liteConfig.setupPassword;
}

void startAp()
{
    if (apActive) return;
    WiFi.mode(configured(WifiProfile::HOME) || configured(WifiProfile::MOBILE)
        ? WIFI_AP_STA : WIFI_AP);
    const String pass = apPassword();
    apActive = WiFi.softAP(motFallbackApSsid().c_str(), pass.c_str(), 1, false, 4);
    if (!apActive) {
        reason = "fallback AP start failed";
        Serial.println("WiFi AP: failed to start");
        return;
    }
    Serial.printf("WiFi AP: %s at %s access=%s\n", motFallbackApSsid().c_str(),
                  WiFi.softAPIP().toString().c_str(),
                  liteConfigAdminConfigured() ? "admin" : "setup");
    if (!liteConfigAdminConfigured())
        Serial.printf("FIRST SETUP AP PASSWORD: %s\n", pass.c_str());
}

void stopAp()
{
    if (!apActive) return;
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    apActive = false;
    Serial.println("WiFi: stable station; fallback AP stopped");
}

void beginProfile(WifiProfile profile, const char *why)
{
    if (!configured(profile)) return;
    WiFi.mode(apActive ? WIFI_AP_STA : WIFI_STA);
    WiFi.disconnect(false, false);
    WiFi.begin(ssid(profile).c_str(), password(profile).c_str());
    targetProfile = profile;
    activeProfile = WifiProfile::NONE;
    attempting = true;
    attemptStartedMs = millis();
    connectedSinceMs = 0;
    previouslyOnline = false;
    reason = why;
    Serial.printf("WiFi: trying %s profile\n", profileName(profile));
}

void retryLater(const char *why)
{
    WiFi.disconnect(false, false);
    attempting = false;
    targetProfile = WifiProfile::NONE;
    activeProfile = WifiProfile::NONE;
    nextRetryMs = millis() + RETRY_INTERVAL_MS;
    reason = why;
    startAp();
}

void tryPreferred()
{
    if (configured(WifiProfile::HOME)) beginProfile(WifiProfile::HOME, "preferred retry");
    else if (configured(WifiProfile::MOBILE)) beginProfile(WifiProfile::MOBILE, "mobile-only retry");
    else retryLater("no WiFi configured");
}
}

void liteNetworkSetup()
{
    WiFi.persistent(false);
    WiFi.setSleep(false);
    WiFi.setAutoReconnect(false);
    WiFi.setHostname(motHostname().c_str());
    if (!liteConfigAdminConfigured()) startAp();
    tryPreferred();
}

void liteNetworkLoop()
{
    const uint32_t now = millis();
    if (stationOnline()) {
        if (!previouslyOnline) {
            activeProfile = targetProfile;
            attempting = false;
            connectedSinceMs = now;
            reason = String(profileName(activeProfile)) + " connected";
            Serial.printf("WiFi: %s connected ip=%s rssi=%d dBm\n",
                          profileName(activeProfile), WiFi.localIP().toString().c_str(), WiFi.RSSI());
            configTime(0, 0, "pool.ntp.org", "time.cloudflare.com");
            if (!mdnsStarted) mdnsStarted = MDNS.begin(motHostname().c_str());
        }
        previouslyOnline = true;
        if (apActive && liteConfigAdminConfigured() && now - connectedSinceMs >= STABLE_INTERVAL_MS)
            stopAp();
        return;
    }

    if (previouslyOnline) {
        Serial.printf("WiFi: %s connection lost\n", profileName(activeProfile));
        reason = String(profileName(activeProfile)) + " lost";
        activeProfile = WifiProfile::NONE;
        attempting = false;
        nextRetryMs = now;
        startAp();
    }
    previouslyOnline = false;

    if (attempting) {
        if (now - attemptStartedMs < CONNECT_TIMEOUT_MS) return;
        if (targetProfile == WifiProfile::HOME && configured(WifiProfile::MOBILE))
            beginProfile(WifiProfile::MOBILE, "home timeout");
        else
            retryLater(targetProfile == WifiProfile::HOME ? "home timeout" : "mobile timeout");
        return;
    }
    if (static_cast<int32_t>(now - nextRetryMs) >= 0) tryPreferred();
}

bool liteNetworkReady() { return stationOnline(); }
bool liteNetworkApActive() { return apActive; }
String liteNetworkApSsid() { return motFallbackApSsid(); }
String liteNetworkProfileName() { return profileName(activeProfile); }
String liteNetworkState()
{
    if (stationOnline()) return "connected";
    if (attempting) return "connecting";
    if (apActive) return "fallback-ap";
    return "retry-wait";
}
String liteNetworkReason() { return reason; }
