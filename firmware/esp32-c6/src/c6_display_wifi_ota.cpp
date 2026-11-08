#include "c6_display_wifi_ota.h"

#ifdef MOT_REMOTE_DISPLAY_WIFI_OTA

#include <LittleFS.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_system.h>

#include "c6_network.h"
#include "c6_cloud_worker.h"
#include "c6_bm2_diag.h"
#include "display/mot_display_ble_protocol.h"

namespace {
constexpr uint32_t kSessionLifetimeMs = 15U * 60U * 1000U;
constexpr uint32_t kSessionLifetimeSeconds = kSessionLifetimeMs / 1000U;
constexpr char kDownloadPath[] = "/api/remote-ota/display.bin";

WebServer *webServer = nullptr;
String artifactPath;
String token;
bool active = false;
bool pending = false;
bool peerReconnected = false;
uint32_t expiresAtMs = 0;
MotDisplayBle::DisplayOtaPrivateWifiV1 grant{};

String randomHex(size_t bytes)
{
    static constexpr char digits[] = "0123456789abcdef";
    String result;
    result.reserve(bytes * 2U);
    for (size_t index = 0; index < bytes; ++index) {
        const uint8_t value = static_cast<uint8_t>(esp_random());
        result += digits[value >> 4];
        result += digits[value & 0x0FU];
    }
    return result;
}

void sendArtifact()
{
    if (!active || !webServer || webServer->arg("token") != token) {
        if (webServer) webServer->send(403, "text/plain", "forbidden");
        return;
    }
    File file = LittleFS.open(artifactPath, "r");
    if (!file || file.size() != grant.imageSize) {
        if (file) file.close();
        webServer->send(409, "text/plain", "artifact_unavailable");
        return;
    }
    webServer->sendHeader("Cache-Control", "no-store");
    const size_t sent = webServer->streamFile(file, "application/octet-stream");
    file.close();
    Serial.printf("Display WiFi OTA: streamed %u/%lu bytes\n",
                  static_cast<unsigned>(sent),
                  static_cast<unsigned long>(grant.imageSize));
}
}

void c6DisplayWifiOtaRegisterRoutes(WebServer &server)
{
    webServer = &server;
    server.on(kDownloadPath, HTTP_GET, sendArtifact);
}

bool c6DisplayWifiOtaStart(const char *path, uint32_t imageSize)
{
    if (!path || !path[0] || imageSize == 0 || !c6NetworkOnline() ||
        c6NetworkApActive() || !LittleFS.begin(false))
        return false;
    File file = LittleFS.open(path, "r");
    const bool validFile = file && file.size() == imageSize;
    if (file) file.close();
    if (!validFile) return false;

    // The grant is prepared synchronously when the display requests it. Use
    // those exact credentials here after the cloud worker has yielded WiFi;
    // generating a second session would publish a stale SSID over BLE.
    if (!MotDisplayBle::valid(grant) || grant.imageSize != imageSize ||
        !grant.ssid[0] || !grant.password[0] || !grant.token[0])
        return false;
    const int stationChannel = c6NetworkChannel();
    c6NetworkSetPeerApLease(true);
    WiFi.mode(WIFI_AP_STA);
    if (!WiFi.softAP(grant.ssid, grant.password,
                     stationChannel > 0 ? stationChannel : 1, false, 1)) {
        token = "";
        c6NetworkSetPeerApLease(false);
        return false;
    }

    artifactPath = path;
    active = true;
    expiresAtMs = millis() + kSessionLifetimeMs;
    const IPAddress host = WiFi.softAPIP();
    for (size_t index = 0; index < sizeof(grant.host); ++index)
        grant.host[index] = host[index];
    grant.port = 80;
    grant.imageSize = imageSize;
    grant.expiresInSeconds = kSessionLifetimeSeconds;
    MotDisplayBle::seal(grant);
    Serial.printf("Display WiFi OTA: private session active ssid=%s host=%s channel=%d\n",
                  grant.ssid, host.toString().c_str(),
                  stationChannel > 0 ? stationChannel : 1);
    return true;
}

bool c6DisplayWifiOtaRequest(const char *path, uint32_t imageSize)
{
    if (active) return true;
    if (!path || !path[0] || imageSize == 0) return false;
    artifactPath = path;
    const String ssid = "MOT-OTA-" + randomHex(3);
    const String password = randomHex(12);
    token = randomHex(16);
    grant = {};
    grant.magic = MotDisplayBle::kMagic;
    grant.version = 1;
    grant.flags = 0x01U;
    strlcpy(grant.ssid, ssid.c_str(), sizeof(grant.ssid));
    strlcpy(grant.password, password.c_str(), sizeof(grant.password));
    strlcpy(grant.token, token.c_str(), sizeof(grant.token));
    grant.host[0] = 192;
    grant.host[1] = 168;
    grant.host[2] = 4;
    grant.host[3] = 1;
    grant.port = 80;
    grant.imageSize = imageSize;
    grant.expiresInSeconds = kSessionLifetimeSeconds;
    MotDisplayBle::seal(grant);
    pending = true;
    c6Bm2DiagStopScan();
    c6CloudWorkerRequestDisplayOtaPause();
    Serial.println("Display WiFi OTA: exclusive mode requested");
    return true;
}

void c6DisplayWifiOtaStop()
{
    if (active) {
        WiFi.softAPdisconnect(true);
        c6NetworkSetPeerApLease(false);
        if (c6NetworkOnline()) WiFi.mode(WIFI_STA);
        Serial.println("Display WiFi OTA: private session stopped");
    }
    else c6NetworkSetPeerApLease(false);
    active = false;
    pending = false;
    expiresAtMs = 0;
    artifactPath = "";
    token = "";
    grant = {};
    peerReconnected = false;
    c6CloudWorkerReleaseDisplayOtaPause();
}

void c6DisplayWifiOtaPeerReconnected()
{
    if (active) peerReconnected = true;
}

void c6DisplayWifiOtaLoop()
{
    if (peerReconnected) {
        Serial.println("Display WiFi OTA: peer reconnected, releasing private session");
        c6DisplayWifiOtaStop();
        return;
    }
    if (pending && !active && c6CloudWorkerDisplayOtaPauseReady()) {
        const String requestedPath = artifactPath;
        const uint32_t requestedSize = grant.imageSize;
        pending = false;
        if (!c6DisplayWifiOtaStart(requestedPath.c_str(), requestedSize)) {
            Serial.println("Display WiFi OTA: private session start failed after exclusive pause");
            c6DisplayWifiOtaStop();
        }
    }
    if (active && static_cast<int32_t>(millis() - expiresAtMs) >= 0)
        c6DisplayWifiOtaStop();
}

bool c6DisplayWifiOtaActive() { return active; }
bool c6DisplayWifiOtaGrantReady() { return MotDisplayBle::valid(grant); }
bool c6DisplayWifiOtaExclusiveMode() { return pending || active; }
const void *c6DisplayWifiOtaGrantData() { return &grant; }
size_t c6DisplayWifiOtaGrantSize() { return sizeof(grant); }

#else

void c6DisplayWifiOtaRegisterRoutes(WebServer &) {}
bool c6DisplayWifiOtaStart(const char *, uint32_t) { return false; }
bool c6DisplayWifiOtaRequest(const char *, uint32_t) { return false; }
void c6DisplayWifiOtaStop() {}
void c6DisplayWifiOtaPeerReconnected() {}
void c6DisplayWifiOtaLoop() {}
bool c6DisplayWifiOtaActive() { return false; }
bool c6DisplayWifiOtaGrantReady() { return false; }
bool c6DisplayWifiOtaExclusiveMode() { return false; }
const void *c6DisplayWifiOtaGrantData() { return nullptr; }
size_t c6DisplayWifiOtaGrantSize() { return 0; }

#endif
