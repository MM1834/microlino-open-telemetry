#include "lite_web.h"

#include <Arduino.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_system.h>

#include "lite_abrp.h"
#include "lite_aws.h"
#include "lite_can.h"
#include "lite_config.h"
#include "lite_network.h"
#include "lite_supply.h"
#include "system/device_id.h"
#include "telemetry/telemetry.h"
#include "web/local_ota.h"
#include "web/local_web_security.h"

namespace {
constexpr char VERSION[] = "MOT-LITE-WICAN-001-REV14";
WebServer server(80);
LocalOtaOptions otaOptions;
bool rebootPending = false;
uint32_t rebootAtMs = 0;

String htmlEscape(String value)
{
    value.replace("&", "&amp;"); value.replace("<", "&lt;");
    value.replace(">", "&gt;"); value.replace("\"", "&quot;"); value.replace("'", "&#39;");
    return value;
}

String jsonEscape(String value)
{
    value.replace("\\", "\\\\"); value.replace("\"", "\\\"");
    value.replace("\n", "\\n"); value.replace("\r", "\\r");
    return value;
}

String header(const char *title)
{
    String out = "<!doctype html><html><head><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'><title>";
    out += title;
    out += "</title><style>body{font-family:system-ui;margin:24px;max-width:820px;background:#f7f8fa;color:#18202b}.card{background:#fff;border:1px solid #d9dee7;border-radius:12px;padding:16px;margin:12px 0}input,select{width:100%;padding:9px;margin:4px 0 12px;box-sizing:border-box}input[type=checkbox]{width:auto}button{padding:10px 16px}.primary{background:#175cd3;color:#fff;border:0;border-radius:4px}.muted{color:#667085}pre{white-space:pre-wrap;background:#101828;color:#e4e7ec;padding:12px;border-radius:8px}a{color:#175cd3}</style></head><body>";
    return out;
}

bool requireAdmin() { return LocalWebSecurity::authenticate(server, liteConfig.adminPassword); }

bool requireSetup()
{
    if (liteConfigAdminConfigured()) return requireAdmin();
    if (!server.authenticate("setup", liteConfig.setupPassword.c_str())) {
        server.requestAuthentication();
        return false;
    }
    return true;
}

void scheduleReboot() { rebootPending = true; rebootAtMs = millis() + 2000; }

void setupPage()
{
    if (liteConfigAdminConfigured()) {
        if (!requireAdmin()) return;
        server.sendHeader("Location", "/status"); server.send(303); return;
    }
    if (!requireSetup()) return;
    String out = header("MOT Lite Setup");
    out += "<h1>MOT Lite Setup</h1><p class='muted'>Create the local administrator password. It will protect this WebUI and the fallback access point.</p>";
    out += "<form method='POST' action='/setup'><div class='card'><label>New password (12-63 printable characters)</label><input type='password' name='password' minlength='12' maxlength='63' required><label>Repeat password</label><input type='password' name='confirm' minlength='12' maxlength='63' required><button class='primary'>Save and restart</button></div></form></body></html>";
    server.send(200, "text/html", out);
}

void setupSave()
{
    if (liteConfigAdminConfigured()) { server.send(409, "text/plain", "Setup already complete"); return; }
    if (!requireSetup() || !LocalWebSecurity::requireSameOrigin(server)) return;
    if (server.arg("password") != server.arg("confirm")) {
        server.send(400, "text/plain", "Passwords do not match"); return;
    }
    if (!liteConfigSetAdminPassword(server.arg("password"))) {
        server.send(400, "text/plain", "Password must be 12-63 printable characters"); return;
    }
    server.send(200, "text/html", header("Saved") + "<h1>Password saved</h1><p>Reconnect after restart and sign in as <b>admin</b>.</p></body></html>");
    scheduleReboot();
}

String optionalFloat(bool valid, float value, uint8_t decimals)
{
    return valid && !isnan(value) ? String(value, static_cast<unsigned int>(decimals)) : String("null");
}

String diagnosticsJson()
{
    const bool v2 = liteConfig.canProfile == LiteCanProfile::V2;
    String out = "{\"deviceId\":\"" + motDeviceId() + "\",\"firmware\":\"" + String(VERSION) + "\"";
    out += ",\"uptimeSec\":" + String(millis() / 1000UL) + ",\"freeHeap\":" + String(ESP.getFreeHeap());
    out += ",\"network\":{\"state\":\"" + jsonEscape(liteNetworkState()) + "\",\"profile\":\"" + jsonEscape(liteNetworkProfileName()) + "\",\"ip\":\"" + (liteNetworkReady() ? WiFi.localIP().toString() : String()) + "\",\"rssi\":" + String(liteNetworkReady() ? WiFi.RSSI() : 0) + ",\"apActive\":" + String(liteNetworkApActive() ? "true" : "false") + ",\"apSsid\":\"" + jsonEscape(liteNetworkApSsid()) + "\",\"reason\":\"" + jsonEscape(liteNetworkReason()) + "\"}";
    out += ",\"can\":{\"mode\":\"listen-only\",\"bitrate\":500000,\"profile\":\"" + String(liteConfigCanProfileName()) + "\",\"frames\":" + String(liteCanFrames()) + ",\"errors\":" + String(liteCanErrors()) + "}";
    out += ",\"supply\":{\"valid\":" + String(liteSupplyValid() ? "true" : "false");
    out += ",\"adcMillivolts\":" + String(liteSupplyAdcMillivolts());
    out += ",\"voltage\":" + optionalFloat(liteSupplyValid(), liteSupplyVoltage(), 2);
    out += ",\"undervoltage\":" + String(liteSupplyUndervoltage() ? "true" : "false");
    out += ",\"state\":\"" + String(liteSupplyStateName()) + "\"}";
    const bool socValid = v2 ? telemetry.bms.standardSocValid : telemetry.bms.pioneerSocValid;
    const float soc = v2 ? telemetry.bms.socPercent : telemetry.bms.socDisplay;
    out += ",\"telemetry\":{\"soc\":" + optionalFloat(socValid, soc, 1);
    out += ",\"vcuSoftwareVersion\":";
    if (!v2 && telemetry.vehicleSoftware.vcuValid) {
        out += "\"" + String(telemetry.vehicleSoftware.vcuMajor) + "." +
            String(telemetry.vehicleSoftware.vcuMinor) + "." +
            String(telemetry.vehicleSoftware.vcuBuild) + "\"";
    } else out += "null";
    if (!v2) out += ",\"socInternal\":" + optionalFloat(telemetry.bms.pioneerSocValid, telemetry.bms.socInternal, 1);
    if (v2) out += ",\"soh\":" + optionalFloat(telemetry.bms.sohValid, telemetry.bms.sohPercent, 1);
    out += ",\"packVoltageV\":" + optionalFloat(telemetry.bms.packStatusValid, telemetry.bms.packVoltageMv / 1000.0f, 3);
    out += ",\"packCurrentA\":" + optionalFloat(telemetry.bms.packCurrentValid, telemetry.bms.packCurrentA, 1);
    out += ",\"packPowerW\":" + optionalFloat(telemetry.bms.packCurrentValid, telemetry.bms.packPowerW, 0);
    out += ",\"vehiclePowerW\":" + optionalFloat(telemetry.bms.packCurrentValid, telemetry.bms.vehiclePowerW, 0);
    out += ",\"cellMinMv\":" + String(telemetry.bms.cellVoltagesValid ? telemetry.bms.minCellVoltageMv : 0);
    out += ",\"cellMaxMv\":" + String(telemetry.bms.cellVoltagesValid ? telemetry.bms.maxCellVoltageMv : 0);
    out += ",\"cellDeltaMv\":" + String(telemetry.bms.cellVoltagesValid ? telemetry.bms.cellVoltageDeltaMv : 0);
    out += ",\"regenerating\":" + String(telemetry.bms.isRegenerating ? "true" : "false");
    out += ",\"discharging\":" + String(telemetry.bms.isDischarging ? "true" : "false");
    out += ",\"plugged\":" + String(telemetry.bms.plugged ? "true" : "false") + ",\"charging\":" + String(telemetryIsCharging() ? "true" : "false") + "}";
    out += ",\"aws\":\"" + jsonEscape(liteAwsStatus()) + "\",\"abrp\":\"" + jsonEscape(liteAbrpStatus()) + "\"}";
    return out;
}

void statusPage()
{
    if (!requireAdmin()) return;
    String out = header("MOT Lite Status");
    out += "<h1>Microlino Open Telemetry Lite</h1><p>" + String(VERSION) + " · " MOT_BOARD " · " + motDeviceId() + "</p>";
    out += "<div class='card'><h2>Status</h2><pre id='status'>Loading...</pre><button onclick='loadStatus()'>Refresh</button></div>";
    out += "<p><a href='/config'>Configuration</a> · <a href='/update'>Local OTA</a> · <a href='/api/status'>JSON diagnostics</a></p>";
    out += "<script>async function loadStatus(){const r=await fetch('/api/status');document.getElementById('status').textContent=JSON.stringify(await r.json(),null,2)}loadStatus()</script></body></html>";
    server.send(200, "text/html", out);
}

String selected(bool value) { return value ? " selected" : ""; }

bool validWifiPassword(const String &password)
{
    return password.isEmpty() || (password.length() >= 8 && password.length() <= 63);
}

void configPage()
{
    if (!requireAdmin()) return;
    const bool v2 = liteConfig.canProfile == LiteCanProfile::V2;
    String out = header("MOT Lite Configuration");
    out += "<h1>Configuration</h1><form method='POST' action='/save'>";
    out += "<div class='card'><h2>WiFi</h2><label>Home SSID</label><input name='ssid' maxlength='32' value='" + htmlEscape(liteConfig.wifiSsid) + "'><label>Home password</label><input type='password' name='wifiPassword' maxlength='63' placeholder='Leave blank to keep current'><label>Mobile hotspot SSID (optional)</label><input name='ssid2' maxlength='32' value='" + htmlEscape(liteConfig.wifi2Ssid) + "'><label>Mobile hotspot password</label><input type='password' name='wifi2Password' maxlength='63' placeholder='Leave blank to keep current'></div>";
    out += "<div class='card'><h2>Standard-CAN decoder</h2><select name='canProfile'><option value='v1'" + selected(!v2) + ">V1 / Pioneer</option><option value='v2'" + selected(v2) + ">V2 / large battery</option></select><p class='muted'>SoH is available only with the V2 decoder. CAN remains listen-only.</p></div>";
    out += "<div class='card'><h2>Services</h2><label><input type='checkbox' name='cloudEnabled'" + String(liteConfig.motCloudEnabled ? " checked" : "") + "> MOT Cloud</label><h3>ABRP</h3><label><input type='checkbox' name='abrpEnabled'" + String(liteConfig.abrpEnabled ? " checked" : "") + "> Enable ABRP</label><label>API key</label><input type='password' name='abrpKey' maxlength='192' placeholder='Leave blank to keep current'><label>User token</label><input type='password' name='abrpToken' maxlength='192' placeholder='Leave blank to keep current'><p class='muted'>Stored credentials are never displayed. GPS and speed are supplied by the ABRP phone app.</p></div>";
    out += "<div class='card'><h2>Administration</h2><label><input type='checkbox' name='otaEnabled'" + String(liteConfig.otaEnabled ? " checked" : "") + "> Enable local OTA</label><label>New administrator/AP password</label><input type='password' name='adminPassword' minlength='12' maxlength='63' placeholder='Leave blank to keep current'><label>Repeat new password</label><input type='password' name='adminConfirm' minlength='12' maxlength='63' placeholder='Leave blank to keep current'></div><button class='primary'>Save and restart</button></form>";
    out += "<form method='POST' action='/api/abrp/clear'><div class='card'><h2>ABRP credentials</h2><button onclick=\"return confirm('Delete ABRP credentials?')\">Delete credentials</button></div></form><p><a href='/status'>Status</a></p></body></html>";
    server.send(200, "text/html", out);
}

void saveConfig()
{
    if (!requireAdmin() || !LocalWebSecurity::requireSameOrigin(server)) return;
    String ssid = server.arg("ssid"); ssid.trim();
    String ssid2 = server.arg("ssid2"); ssid2.trim();
    if (ssid.length() > 32 || ssid2.length() > 32 ||
        !validWifiPassword(server.arg("wifiPassword")) ||
        !validWifiPassword(server.arg("wifi2Password"))) {
        server.send(400, "text/plain", "Invalid WiFi configuration"); return;
    }
    const String newPassword = server.arg("adminPassword");
    if (newPassword != server.arg("adminConfirm")) { server.send(400, "text/plain", "Administrator passwords do not match"); return; }

    liteConfig.wifiSsid = ssid;
    if (!server.arg("wifiPassword").isEmpty()) liteConfig.wifiPassword = server.arg("wifiPassword");
    if (ssid.isEmpty()) liteConfig.wifiPassword = "";
    liteConfig.wifi2Ssid = ssid2;
    if (!server.arg("wifi2Password").isEmpty()) liteConfig.wifi2Password = server.arg("wifi2Password");
    if (ssid2.isEmpty()) liteConfig.wifi2Password = "";
    liteConfig.canProfile = server.arg("canProfile") == "v2" ? LiteCanProfile::V2 : LiteCanProfile::V1;
    liteConfig.motCloudEnabled = server.hasArg("cloudEnabled");
    liteConfig.abrpEnabled = server.hasArg("abrpEnabled");
    liteConfig.otaEnabled = server.hasArg("otaEnabled");
    String abrpKey = liteConfig.abrpApiKey;
    String abrpToken = liteConfig.abrpUserToken;
    if (!server.arg("abrpKey").isEmpty()) abrpKey = server.arg("abrpKey");
    if (!server.arg("abrpToken").isEmpty()) abrpToken = server.arg("abrpToken");
    if (abrpKey.length() > 192 || abrpToken.length() > 192) { server.send(400, "text/plain", "Invalid ABRP credentials"); return; }
    if (!newPassword.isEmpty() && !liteConfigSetAdminPassword(newPassword)) { server.send(400, "text/plain", "Invalid administrator password"); return; }
    liteConfig.abrpApiKey = abrpKey;
    liteConfig.abrpUserToken = abrpToken;
    liteConfigSave();
    server.send(200, "text/html", header("Saved") + "<h1>Configuration saved</h1><p>Restarting.</p></body></html>");
    scheduleReboot();
}

void abrpClear()
{
    if (!requireAdmin() || !LocalWebSecurity::requireSameOrigin(server)) return;
    liteConfigClearAbrp();
    server.sendHeader("Location", "/config"); server.send(303);
}
}

void liteWebSetup()
{
    LocalWebSecurity::collectSecurityHeaders(server);
    server.on("/", HTTP_GET, [] { if (liteConfigAdminConfigured()) statusPage(); else setupPage(); });
    server.on("/setup", HTTP_GET, setupPage);
    server.on("/setup", HTTP_POST, setupSave);
    server.on("/status", HTTP_GET, statusPage);
    server.on("/api/status", HTTP_GET, [] { if (requireAdmin()) server.send(200, "application/json", diagnosticsJson()); });
    server.on("/config", HTTP_GET, configPage);
    server.on("/save", HTTP_POST, saveConfig);
    server.on("/api/abrp/clear", HTTP_POST, abrpClear);
    server.on("/favicon.ico", [] { server.send(204); });
    otaOptions.adminPassword = liteConfig.adminPassword;
    otaOptions.enabled = liteConfig.otaEnabled;
    otaOptions.firmwareLabel = String(VERSION) + " · " + MOT_BOARD + " · " + motDeviceId();
    localOtaSetup(server, &otaOptions);
    server.onNotFound([] { if (requireAdmin()) server.send(404, "text/plain", "Not found"); });
    server.begin();
    Serial.println("Local authenticated WebUI started");
}

void liteWebLoop()
{
    server.handleClient();
    localOtaLoop();
    if (rebootPending && static_cast<int32_t>(millis() - rebootAtMs) >= 0) ESP.restart();
}
