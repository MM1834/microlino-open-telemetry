#include <Arduino.h>
#include <WiFi.h>
#include "telemetry/telemetry.h"
#include "lite_abrp.h"
#include "lite_aws.h"
#include "lite_can.h"
#include "lite_config.h"
#include "lite_network.h"
#include "lite_status_led.h"
#include "lite_supply.h"
#include "lite_telemetry_cadence.h"
#include "lite_web.h"

namespace {
constexpr char VERSION[] = "MOT-LITE-WICAN-001-REV14";
String command;
uint32_t lastStatusMs = 0;

void handleCommand(String value)
{
    value.trim();
    if (value == "setup status") {
        if (liteConfigAdminConfigured()) Serial.println("Local admin configured; use admin recover only with physical authorization");
        else Serial.println("Setup user=setup AP=" + liteNetworkApSsid() + " password=" + liteConfig.setupPassword + " url=http://192.168.4.1/");
        return;
    }
    if (value == "admin recover") {
        const String password = liteConfigRecoverAdminPassword();
        Serial.println("LOCAL ADMIN PASSWORD REPLACED: " + password);
        Serial.println("WiFi and service configuration retained; restarting");
        Serial.flush(); delay(100); ESP.restart();
        return;
    }
    if (value == "status") {
        const bool socAvailable = liteConfig.canProfile == LiteCanProfile::V2
            ? telemetry.bms.standardSocValid : telemetry.bms.pioneerSocValid;
        Serial.printf("MOT Lite %s heap=%u wifi=%s profile=%s ap=%s CANprofile=%s CANrx=%u CANerr=%u CANmonitor=%s SOC=%s power=%s charging=%s\n",
            VERSION, ESP.getFreeHeap(), liteNetworkState().c_str(), liteNetworkProfileName().c_str(),
            liteNetworkApActive() ? "on" : "off",
            liteConfigCanProfileName(), liteCanFrames(), liteCanErrors(),
            liteCanMonitorEnabled() ? "on" : "off",
            socAvailable ? "available" : "unavailable",
            telemetry.bms.packCurrentValid ? "available" : "unavailable",
            telemetryIsCharging() ? "yes" : "no");
        Serial.println("ABRP: " + liteAbrpStatus());
        Serial.println("AWS: " + liteAwsStatus());
        Serial.printf("12V: state=%s adc_mv=%u voltage=%s undervoltage=%s\n",
            liteSupplyStateName(), liteSupplyAdcMillivolts(),
            liteSupplyValid() ? String(liteSupplyVoltage(), 2).c_str() : "unavailable",
            liteSupplyUndervoltage() ? "yes" : "no");
        if (liteConfig.canProfile == LiteCanProfile::V1 && telemetry.vehicleSoftware.vcuValid) {
            Serial.printf("VCU software: %u.%u.%u\n",
                          telemetry.vehicleSoftware.vcuMajor,
                          telemetry.vehicleSoftware.vcuMinor,
                          telemetry.vehicleSoftware.vcuBuild);
        } else {
            Serial.println("VCU software: unavailable");
        }
        return;
    }
    if (value == "can monitor on" || value == "can monitor off") {
        liteCanSetMonitor(value.endsWith("on"));
        Serial.println(value.endsWith("on")
            ? "CAN monitor enabled: passive receive only; max one line per ID per second"
            : "CAN monitor disabled");
        return;
    }
    if (value == "can diag") {
        liteCanPrintDiagnostics();
        return;
    }
    if (value == "can profile v1" || value == "can profile v2") {
        liteConfigSetCanProfile(value.endsWith("v2")
            ? LiteCanProfile::V2 : LiteCanProfile::V1);
        Serial.printf("CAN profile saved: %s; restarting\n", liteConfigCanProfileName());
        Serial.flush();
        delay(100);
        ESP.restart();
        return;
    }
    if (value.startsWith("wifi set ")) {
        const String fields = value.substring(9);
        const int separator = fields.indexOf('|');
        const bool ok = separator > 0 && liteConfigSetWifi(
            fields.substring(0, separator), fields.substring(separator + 1));
        Serial.println(ok ? "WiFi saved; restart required" : "WiFi not saved");
        return;
    }
    if (value.startsWith("wifi2 set ")) {
        const String fields = value.substring(10);
        const int separator = fields.indexOf('|');
        const bool ok = separator > 0 && liteConfigSetWifi2(
            fields.substring(0, separator), fields.substring(separator + 1));
        Serial.println(ok ? "Mobile WiFi saved; restart required" : "Mobile WiFi not saved");
        return;
    }
    if (value == "wifi clear") { liteConfigClearWifi(); Serial.println("Home WiFi cleared; restart required"); return; }
    if (value == "wifi2 clear") { liteConfigClearWifi2(); Serial.println("Mobile WiFi cleared; restart required"); return; }
    if (value == "abrp enable" || value == "abrp disable") {
        liteConfigSetAbrpEnabled(value.endsWith("enable"));
        Serial.println("MOT ABRP Lite setting saved; credentials unchanged; restart required");
        return;
    }
    if (value.startsWith("abrp set ")) {
        const String fields = value.substring(9);
        const int separator = fields.indexOf('|');
        const bool ok = separator > 0 && liteConfigSetAbrpCredentials(
            fields.substring(0, separator), fields.substring(separator + 1));
        Serial.println(ok ? "MOT ABRP Lite credentials saved" : "Credentials not saved");
        return;
    }
    if (value == "abrp clear") {
        liteConfigClearAbrp();
        Serial.println("MOT ABRP Lite disabled; credentials deleted");
        return;
    }
    if (value == "cloud enable" || value == "cloud disable") {
        liteConfigSetMotCloudEnabled(value.endsWith("enable"));
        Serial.println("MOT Cloud setting saved; credentials unchanged; restart required");
        return;
    }
    Serial.println("Commands: status | setup status | admin recover | can profile v1 | can profile v2 | can diag | can monitor on | can monitor off | wifi set <ssid>|<password> | wifi clear | wifi2 set <ssid>|<password> | wifi2 clear | abrp set <api-key>|<token> | abrp enable | abrp disable | abrp clear | cloud enable | cloud disable");
}

void serialLoop()
{
    while (Serial.available()) {
        const char c = Serial.read();
        if (c == '\n' || c == '\r') {
            if (!command.isEmpty()) { handleCommand(command); command = ""; }
        } else if (command.length() < 256) command += c;
    }
}
}

void setup()
{
    Serial.begin(115200);
    delay(250);
    telemetryInit();
    liteConfigLoad();
    liteSupplySetup();
    liteTelemetryCadenceSetup();
    Serial.printf("%s %s\n", VERSION, MOT_BOARD);
    Serial.println("CAN safety: software TWAI listen-only; transceiver is not physically receive-only");
    if (!liteCanSetup()) Serial.println("CAN: listen-only startup failed");
    liteNetworkSetup();
    liteStatusLedSetup();
    liteWebSetup();
    liteAwsSetup();
    liteAbrpSetup();
}

void loop()
{
    liteCanLoop();
    liteSupplyLoop();
    liteTelemetryCadenceUpdate();
    liteNetworkLoop();
    liteWebLoop();
    liteStatusLedLoop();
    liteAwsLoop();
    liteAbrpLoop();
    serialLoop();
    telemetryUpdateSystemRuntime();
    if (millis() - lastStatusMs >= 30000) {
        lastStatusMs = millis();
        Serial.printf("MOT Lite alive heap=%u CANrx=%u CANerr=%u\n",
                      ESP.getFreeHeap(), liteCanFrames(), liteCanErrors());
    }
    delay(1);
}
