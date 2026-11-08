#include "c6_config.h"

#include <Preferences.h>
#include <ArduinoJson.h>
#include <cctype>

#include "c6_dual_can.h"
#include "c6_offline_cache.h"
#include "web/local_web_security.h"

namespace {
constexpr char PREFERENCES_NAMESPACE[] = "mot";
constexpr char LOCAL_PERIPHERAL_ADDRESS_KEYS[][11] = {
    "dev0addr", "dev1addr", "dev2addr", "dev3addr", "dev4addr",
};
constexpr char LOCAL_PERIPHERAL_PROTOCOL_KEYS[][11] = {
    "dev0proto", "dev1proto", "dev2proto", "dev3proto", "dev4proto",
};
Preferences preferences;

bool validBleAddress(String address)
{
    address.trim();
    address.toLowerCase();
    if (address.length() != 17) return false;
    for (size_t index = 0; index < address.length(); ++index) {
        if (index % 3 == 2) {
            if (address[index] != ':') return false;
        } else if (!isxdigit(static_cast<unsigned char>(address[index]))) {
            return false;
        }
    }
    return true;
}

bool validAdminPassword(const String &password)
{
    if (password.length() < 12 || password.length() > 63) return false;
    for (size_t i = 0; i < password.length(); ++i) {
        const uint8_t c = static_cast<uint8_t>(password[i]);
        if (c < 32 || c > 126) return false;
    }
    return true;
}

bool validMqttIdentifier(const String &value, size_t maximumLength)
{
    if (value.isEmpty() || value.length() > maximumLength) return false;
    for (size_t i = 0; i < value.length(); ++i) {
        const char c = value[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '-' || c == '_')) return false;
    }
    return true;
}

}

C6Configuration c6Config;

bool c6ConfigCan1ProfileAllowed(DecoderProfile profile)
{
    return profile == DECODER_PROFILE_STANDARD_CAN_V1_PIONEER ||
           profile == DECODER_PROFILE_STANDARD_CAN_V2;
}

void c6ConfigLoad()
{
    preferences.begin(PREFERENCES_NAMESPACE, true);
    c6Config.can1Profile = decoderProfileNormalize(
        preferences.getUChar("can1", DECODER_PROFILE_STANDARD_CAN_V1_PIONEER),
        DECODER_PROFILE_STANDARD_CAN_V1_PIONEER);
    if (!c6ConfigCan1ProfileAllowed(c6Config.can1Profile)) {
        c6Config.can1Profile = DECODER_PROFILE_STANDARD_CAN_V1_PIONEER;
    }
    c6Config.can2Profile = decoderProfileNormalize(
        preferences.getUChar("can2", DECODER_PROFILE_DISPLAY_CAN),
        DECODER_PROFILE_DISPLAY_CAN);
    c6Config.wifiSsid = preferences.getString("ssid", "");
    c6Config.wifiPassword = preferences.getString("pass", "");
    c6Config.wifi2Ssid = preferences.getString("ssid2", "");
    c6Config.wifi2Password = preferences.getString("pass2", "");
    c6Config.adminPassword = preferences.getString("otaPass", "");
    c6Config.setupPassword = preferences.getString("setupPass", "");
    c6Config.motCloudEnabled = preferences.getBool("cloudEn", true);
    c6Config.abrpEnabled = preferences.getBool("abrpEn", false);
    c6Config.localMqttEnabled = preferences.getBool("mqttEn", false);
    c6Config.localMqttUseClientCertificate = preferences.getBool("mqttMtls", false);
    c6Config.localMqttLocationEnabled = preferences.getBool("mqttLoc", false);
    c6Config.localMqttLocationCleanupPending = preferences.getBool("mqttLocClr", false);
    c6Config.localMqttLegacyCleanupPending = !preferences.getBool("mqttEnv1", false);
    c6Config.localMqttHost = preferences.getString("mqttHost", "");
    c6Config.localMqttPort = preferences.getUShort("mqttPort", 8883);
    c6Config.localMqttVehicleId = preferences.getString("mqttVehicle", "");
    c6Config.localMqttTopicPrefix = preferences.getString("mqttPrefix", "mot");
    c6Config.localMqttUsername = preferences.getString("mqttUser", "");
    c6Config.gpsEnabled = preferences.getBool("gpsEn", true);
    c6Config.offlineCacheEnabled = preferences.getBool("cacheEn", true);
    c6Config.abrpApiKey = preferences.getString("abrpKey", "");
    c6Config.abrpUserToken = preferences.getString("abrpToken", "");
    c6Config.onboardingComplete = preferences.isKey("onboarded")
        ? preferences.getBool("onboarded", false)
        : validAdminPassword(c6Config.adminPassword);
    c6Config.onboardingStep = preferences.getUChar(
        "onboardStep", c6Config.onboardingComplete ? 7 : 1);
    if (c6Config.onboardingStep < 1 || c6Config.onboardingStep > 7) {
        c6Config.onboardingStep = c6Config.onboardingComplete ? 7 : 1;
    }
    c6Config.otaEnabled = preferences.getBool("otaEn", false);
    c6Config.publishIntervalMs = preferences.getUInt("pubMs", 5000);
    if (c6Config.publishIntervalMs < 1000) c6Config.publishIntervalMs = 1000;
    c6Config.localMqttPublishIntervalMs = preferences.getUInt("mqttPubMs", 60000);
    if (c6Config.localMqttPublishIntervalMs < 5000)
        c6Config.localMqttPublishIntervalMs = 5000;
    if (c6Config.localMqttPublishIntervalMs > 3600000)
        c6Config.localMqttPublishIntervalMs = 3600000;
    c6Config.displayLanguage = preferences.getUChar("dispLang", 0);
    if (c6Config.displayLanguage > 3) c6Config.displayLanguage = 0;
    c6Config.displayUnitSystem = preferences.getUChar("dispUnits", 0);
    if (c6Config.displayUnitSystem > 1) c6Config.displayUnitSystem = 0;
    c6Config.displayConfigRevision = preferences.getUShort("dispCfgRev", 0);
    const bool boardBatteryBindingStored =
        preferences.isKey(LOCAL_PERIPHERAL_ADDRESS_KEYS[0]);
    for (size_t index = 0;
         index < static_cast<size_t>(C6LocalPeripheralSlot::Count); ++index) {
        c6Config.localPeripherals[index].address =
            preferences.getString(LOCAL_PERIPHERAL_ADDRESS_KEYS[index], "");
        c6Config.localPeripherals[index].protocol =
            preferences.getString(LOCAL_PERIPHERAL_PROTOCOL_KEYS[index], "");
    }
#ifdef MOT_BATTERY_MONITOR_MIGRATION_ADDRESS
    // One-time migration for the B.025 pilot image. Once stored in NVS the
    // assignment is fully local and can be changed without another firmware.
    // The temporary B.025 discovery image additionally restores its accepted
    // baseline monitor when the slot is empty. This gives protocol discovery a
    // stable known-device comparison even after switching OTA/factory slots.
    // Production images retain the strict one-time/unassignable behavior.
    if (
#ifdef MOT_BLE_SENSOR_DISCOVERY
        c6Config.localPeripherals[0].address.isEmpty()
#else
        !boardBatteryBindingStored && c6Config.localPeripherals[0].address.isEmpty()
#endif
    ) {
        c6Config.localPeripherals[0].address = MOT_BATTERY_MONITOR_MIGRATION_ADDRESS;
        c6Config.localPeripherals[0].protocol = "bm2";
    }
#endif
    preferences.end();

#ifdef MOT_BATTERY_MONITOR_MIGRATION_ADDRESS
    if (
#ifndef MOT_BLE_SENSOR_DISCOVERY
        !boardBatteryBindingStored &&
#endif
        !c6Config.localPeripherals[0].address.isEmpty()) {
        preferences.begin(PREFERENCES_NAMESPACE, false);
        preferences.putString(LOCAL_PERIPHERAL_ADDRESS_KEYS[0],
                              c6Config.localPeripherals[0].address);
        preferences.putString(LOCAL_PERIPHERAL_PROTOCOL_KEYS[0],
                              c6Config.localPeripherals[0].protocol);
        preferences.end();
    }
#endif

    if (c6Config.setupPassword.length() < 12) {
        c6Config.setupPassword = LocalWebSecurity::generateRecoveryPassword();
        preferences.begin(PREFERENCES_NAMESPACE, false);
        preferences.putString("setupPass", c6Config.setupPassword);
        preferences.end();
    }

    Serial.printf("CAN configuration: CAN1=%s, CAN2=%s\n",
                  decoderProfileName(c6Config.can1Profile),
                  decoderProfileName(c6Config.can2Profile));
}

bool c6ConfigSetWifi(const String &ssidValue, const String &passwordValue)
{
    String ssid = ssidValue;
    String password = passwordValue;
    ssid.trim();
    if (ssid.isEmpty() || ssid.length() > 32 || password.length() > 63) return false;
    c6Config.wifiSsid = ssid;
    c6Config.wifiPassword = password;
    preferences.begin(PREFERENCES_NAMESPACE, false);
    preferences.putString("ssid", c6Config.wifiSsid);
    preferences.putString("pass", c6Config.wifiPassword);
    preferences.end();
    return true;
}

void c6ConfigClearWifi()
{
    c6Config.wifiSsid = "";
    c6Config.wifiPassword = "";
    preferences.begin(PREFERENCES_NAMESPACE, false);
    preferences.remove("ssid");
    preferences.remove("pass");
    preferences.end();
}

bool c6ConfigSetWifi2(const String &ssidValue, const String &passwordValue)
{
    String ssid = ssidValue;
    String password = passwordValue;
    ssid.trim();
    if (ssid.isEmpty() || ssid.length() > 32 || password.length() > 63) return false;
    c6Config.wifi2Ssid = ssid;
    c6Config.wifi2Password = password;
    preferences.begin(PREFERENCES_NAMESPACE, false);
    preferences.putString("ssid2", c6Config.wifi2Ssid);
    preferences.putString("pass2", c6Config.wifi2Password);
    preferences.end();
    return true;
}

void c6ConfigClearWifi2()
{
    c6Config.wifi2Ssid = "";
    c6Config.wifi2Password = "";
    preferences.begin(PREFERENCES_NAMESPACE, false);
    preferences.remove("ssid2");
    preferences.remove("pass2");
    preferences.end();
}

void c6ConfigSave()
{
    preferences.begin(PREFERENCES_NAMESPACE, false);
    preferences.putUChar("can1", static_cast<uint8_t>(c6Config.can1Profile));
    preferences.putUChar("can2", static_cast<uint8_t>(c6Config.can2Profile));
    preferences.putString("ssid", c6Config.wifiSsid);
    preferences.putString("pass", c6Config.wifiPassword);
    preferences.putString("ssid2", c6Config.wifi2Ssid);
    preferences.putString("pass2", c6Config.wifi2Password);
    preferences.putString("otaPass", c6Config.adminPassword);
    preferences.putString("setupPass", c6Config.setupPassword);
    preferences.putBool("cloudEn", c6Config.motCloudEnabled);
    preferences.putBool("abrpEn", c6Config.abrpEnabled);
    preferences.putBool("mqttEn", c6Config.localMqttEnabled);
    preferences.putBool("mqttMtls", c6Config.localMqttUseClientCertificate);
    preferences.putBool("mqttLoc", c6Config.localMqttLocationEnabled);
    preferences.putBool("mqttLocClr", c6Config.localMqttLocationCleanupPending);
    preferences.putBool("mqttEnv1", !c6Config.localMqttLegacyCleanupPending);
    preferences.putString("mqttHost", c6Config.localMqttHost);
    preferences.putUShort("mqttPort", c6Config.localMqttPort);
    preferences.putString("mqttVehicle", c6Config.localMqttVehicleId);
    preferences.putString("mqttPrefix", c6Config.localMqttTopicPrefix);
    preferences.putString("mqttUser", c6Config.localMqttUsername);
    preferences.putBool("gpsEn", c6Config.gpsEnabled);
    preferences.putBool("cacheEn", c6Config.offlineCacheEnabled);
    preferences.putString("abrpKey", c6Config.abrpApiKey);
    preferences.putString("abrpToken", c6Config.abrpUserToken);
    preferences.putBool("onboarded", c6Config.onboardingComplete);
    preferences.putUChar("onboardStep", c6Config.onboardingStep);
    preferences.putBool("otaEn", c6Config.otaEnabled);
    preferences.putUInt("pubMs", c6Config.publishIntervalMs);
    preferences.putUInt("mqttPubMs", c6Config.localMqttPublishIntervalMs);
    preferences.putUChar("dispLang", c6Config.displayLanguage);
    preferences.putUChar("dispUnits", c6Config.displayUnitSystem);
    preferences.putUShort("dispCfgRev", c6Config.displayConfigRevision);
    for (size_t index = 0;
         index < static_cast<size_t>(C6LocalPeripheralSlot::Count); ++index) {
        preferences.putString(LOCAL_PERIPHERAL_ADDRESS_KEYS[index],
                              c6Config.localPeripherals[index].address);
        preferences.putString(LOCAL_PERIPHERAL_PROTOCOL_KEYS[index],
                              c6Config.localPeripherals[index].protocol);
    }
    preferences.end();
}

const C6LocalPeripheralBinding &c6ConfigLocalPeripheral(C6LocalPeripheralSlot slot)
{
    return c6Config.localPeripherals[static_cast<size_t>(slot)];
}

bool c6ConfigSetLocalPeripheral(C6LocalPeripheralSlot slot,
    const String &addressValue, const String &protocolValue)
{
    const size_t index = static_cast<size_t>(slot);
    if (index >= static_cast<size_t>(C6LocalPeripheralSlot::Count)) return false;
    String address = addressValue;
    String protocol = protocolValue;
    address.trim(); address.toLowerCase();
    protocol.trim(); protocol.toLowerCase();
    if (!validBleAddress(address) || protocol.isEmpty() || protocol.length() > 12)
        return false;
    c6Config.localPeripherals[index].address = address;
    c6Config.localPeripherals[index].protocol = protocol;
    preferences.begin(PREFERENCES_NAMESPACE, false);
    preferences.putString(LOCAL_PERIPHERAL_ADDRESS_KEYS[index], address);
    preferences.putString(LOCAL_PERIPHERAL_PROTOCOL_KEYS[index], protocol);
    preferences.end();
    return true;
}

void c6ConfigClearLocalPeripheral(C6LocalPeripheralSlot slot)
{
    const size_t index = static_cast<size_t>(slot);
    if (index >= static_cast<size_t>(C6LocalPeripheralSlot::Count)) return;
    c6Config.localPeripherals[index] = {};
    preferences.begin(PREFERENCES_NAMESPACE, false);
    // Keep an explicit empty value so a one-time migration default is not
    // resurrected after the user deliberately unassigns the device.
    preferences.putString(LOCAL_PERIPHERAL_ADDRESS_KEYS[index], "");
    preferences.putString(LOCAL_PERIPHERAL_PROTOCOL_KEYS[index], "");
    preferences.end();
}

bool c6ConfigSetDisplayPresentation(uint8_t language, uint8_t unitSystem,
    uint16_t revision)
{
    if (language > 3 || unitSystem > 1) return false;
    c6Config.displayLanguage = language;
    c6Config.displayUnitSystem = unitSystem;
    c6Config.displayConfigRevision = revision;
    preferences.begin(PREFERENCES_NAMESPACE, false);
    preferences.putUChar("dispLang", language);
    preferences.putUChar("dispUnits", unitSystem);
    preferences.putUShort("dispCfgRev", revision);
    preferences.end();
    return true;
}

bool c6ConfigAdminConfigured()
{
    return validAdminPassword(c6Config.adminPassword);
}

bool c6ConfigSetAdminPassword(const String &value)
{
    String password = value;
    password.trim();
    if (!validAdminPassword(password)) return false;
    c6Config.adminPassword = password;
    return true;
}

bool c6ConfigSetAbrpCredentials(const String &apiKeyValue, const String &userTokenValue)
{
    String apiKey = apiKeyValue;
    String userToken = userTokenValue;
    apiKey.trim(); userToken.trim();
    if (apiKey.length() > 192 || userToken.length() > 192) return false;
    c6Config.abrpApiKey = apiKey;
    c6Config.abrpUserToken = userToken;
    return true;
}

void c6ConfigClearAbrpCredentials()
{
    c6Config.abrpEnabled = false;
    c6Config.abrpApiKey = "";
    c6Config.abrpUserToken = "";
    preferences.begin(PREFERENCES_NAMESPACE, false);
    preferences.putBool("abrpEn", false);
    preferences.remove("abrpKey");
    preferences.remove("abrpToken");
    preferences.end();
}

void c6ConfigSetAbrpEnabled(bool enabled)
{
    c6Config.abrpEnabled = enabled;
    preferences.begin(PREFERENCES_NAMESPACE, false);
    preferences.putBool("abrpEn", enabled);
    preferences.end();
}

void c6ConfigSetMotCloudEnabled(bool enabled)
{
    c6Config.motCloudEnabled = enabled;
    preferences.begin(PREFERENCES_NAMESPACE, false);
    preferences.putBool("cloudEn", enabled);
    preferences.end();
}

void c6ConfigSetLocalMqttEnabled(bool enabled)
{
    c6Config.localMqttEnabled = enabled;
    preferences.begin(PREFERENCES_NAMESPACE, false);
    preferences.putBool("mqttEn", enabled);
    preferences.end();
}

bool c6ConfigSetLocalMqttConnection(const String &hostValue, uint16_t port,
    const String &vehicleIdValue, const String &topicPrefixValue,
    const String &usernameValue, bool useClientCertificate)
{
    String host = hostValue; host.trim();
    String vehicleId = vehicleIdValue; vehicleId.trim();
    String topicPrefix = topicPrefixValue; topicPrefix.trim();
    String username = usernameValue; username.trim();
    if (host.isEmpty() || host.length() > 253 || port == 0 ||
        !validMqttIdentifier(vehicleId, 64) ||
        !validMqttIdentifier(topicPrefix, 32) || username.length() > 128 ||
        (!useClientCertificate && username.isEmpty())) return false;
    if (host.indexOf("://") >= 0 || host.indexOf('/') >= 0 ||
        host.indexOf(' ') >= 0) return false;
    c6Config.localMqttHost = host;
    c6Config.localMqttPort = port;
    c6Config.localMqttVehicleId = vehicleId;
    c6Config.localMqttTopicPrefix = topicPrefix;
    c6Config.localMqttUsername = username;
    c6Config.localMqttUseClientCertificate = useClientCertificate;
    return true;
}

void c6ConfigSetLocalMqttLocationEnabled(bool enabled)
{
    const bool wasEnabled = c6Config.localMqttLocationEnabled;
    c6Config.localMqttLocationEnabled = enabled;
    if (wasEnabled && !enabled) c6Config.localMqttLocationCleanupPending = true;
    preferences.begin(PREFERENCES_NAMESPACE, false);
    preferences.putBool("mqttLoc", enabled);
    preferences.putBool("mqttLocClr", c6Config.localMqttLocationCleanupPending);
    preferences.end();
}

void c6ConfigMarkLocalMqttLocationCleanupComplete()
{
    c6Config.localMqttLocationCleanupPending = false;
    preferences.begin(PREFERENCES_NAMESPACE, false);
    preferences.putBool("mqttLocClr", false);
    preferences.end();
}

void c6ConfigMarkLocalMqttEnvelopeMigrationComplete()
{
    c6Config.localMqttLegacyCleanupPending = false;
    preferences.begin(PREFERENCES_NAMESPACE, false);
    preferences.putBool("mqttEnv1", true);
    preferences.end();
}

void c6ConfigSetOfflineCacheEnabled(bool enabled)
{
    const bool wasEnabled = c6Config.offlineCacheEnabled;
    c6Config.offlineCacheEnabled = enabled;
    preferences.begin(PREFERENCES_NAMESPACE, false);
    preferences.putBool("cacheEn", enabled);
    preferences.end();
    if (wasEnabled && !enabled) c6OfflineCachePurge();
}

String c6ConfigRecoverAdminPassword()
{
    c6Config.adminPassword = LocalWebSecurity::generateRecoveryPassword();
    preferences.begin(PREFERENCES_NAMESPACE, false);
    preferences.putString("otaPass", c6Config.adminPassword);
    preferences.end();
    return c6Config.adminPassword;
}

String c6ConfigExportJson(bool includeSecrets)
{
    JsonDocument doc;
    doc["schemaVersion"] = 1;
    doc["board"] = MOT_BOARD;
    doc["wifiSsid"] = c6Config.wifiSsid;
    if (includeSecrets) doc["wifiPassword"] = c6Config.wifiPassword;
    doc["wifi2Ssid"] = c6Config.wifi2Ssid;
    if (includeSecrets) doc["wifi2Pass"] = c6Config.wifi2Password;
    doc["can1Profile"] = static_cast<int>(c6Config.can1Profile);
    doc["can2Profile"] = static_cast<int>(c6Config.can2Profile);
    doc["publishIntervalMs"] = c6Config.publishIntervalMs;
    doc["localMqttPublishIntervalMs"] = c6Config.localMqttPublishIntervalMs;
    doc["otaEnabled"] = c6Config.otaEnabled;
    doc["motCloudEnabled"] = c6Config.motCloudEnabled;
    doc["abrpEnabled"] = c6Config.abrpEnabled;
    doc["localMqttEnabled"] = false;
    doc["localMqttLocationEnabled"] = false;
    doc["localMqttRequiresLocalReconfiguration"] = true;
    doc["localMqttHost"] = c6Config.localMqttHost;
    doc["localMqttPort"] = c6Config.localMqttPort;
    doc["localMqttVehicleId"] = c6Config.localMqttVehicleId;
    doc["localMqttTopicPrefix"] = c6Config.localMqttTopicPrefix;
    doc["localMqttUsername"] = c6Config.localMqttUsername;
    doc["localMqttUseClientCertificate"] = c6Config.localMqttUseClientCertificate;
    doc["gpsEnabled"] = c6Config.gpsEnabled;
    doc["offlineCacheEnabled"] = c6Config.offlineCacheEnabled;
    doc["onboardingComplete"] = c6Config.onboardingComplete;
    doc["onboardingStep"] = c6Config.onboardingStep;
    if (includeSecrets) {
        doc["abrpApiKey"] = c6Config.abrpApiKey;
        doc["abrpUserToken"] = c6Config.abrpUserToken;
    }
    if (includeSecrets) doc["adminPassword"] = c6Config.adminPassword;
    String result;
    serializeJsonPretty(doc, result);
    return result;
}

bool c6ConfigImportJson(const String &json, String &error)
{
    JsonDocument doc;
    const DeserializationError parseError = deserializeJson(doc, json);
    if (parseError) { error = parseError.c_str(); return false; }
    if (!doc["schemaVersion"].isNull() && doc["schemaVersion"].as<int>() > 1) {
        error = "unsupported schemaVersion";
        return false;
    }
    C6Configuration candidate = c6Config;
    if (!doc["wifiSsid"].isNull()) candidate.wifiSsid = doc["wifiSsid"].as<String>();
    if (!doc["wifiPassword"].isNull()) candidate.wifiPassword = doc["wifiPassword"].as<String>();
    if (!doc["wifi2Ssid"].isNull()) candidate.wifi2Ssid = doc["wifi2Ssid"].as<String>();
    if (!doc["wifi2Pass"].isNull()) candidate.wifi2Password = doc["wifi2Pass"].as<String>();
    if (!doc["can1Profile"].isNull()) {
        candidate.can1Profile = decoderProfileNormalize(
            doc["can1Profile"].as<int>(), DECODER_PROFILE_DISABLED);
        if (!c6ConfigCan1ProfileAllowed(candidate.can1Profile)) {
            error = "CAN1 profile must be Standard-CAN V1 or V2";
            return false;
        }
    }
    if (!doc["can2Profile"].isNull()) candidate.can2Profile = decoderProfileNormalize(doc["can2Profile"].as<int>(), DECODER_PROFILE_DISABLED);
    if (!doc["publishIntervalMs"].isNull()) candidate.publishIntervalMs = doc["publishIntervalMs"].as<uint32_t>();
    if (!doc["localMqttPublishIntervalMs"].isNull())
        candidate.localMqttPublishIntervalMs = doc["localMqttPublishIntervalMs"].as<uint32_t>();
    if (!doc["otaEnabled"].isNull()) candidate.otaEnabled = doc["otaEnabled"].as<bool>();
    if (!doc["motCloudEnabled"].isNull()) candidate.motCloudEnabled = doc["motCloudEnabled"].as<bool>();
    if (!doc["abrpEnabled"].isNull()) candidate.abrpEnabled = doc["abrpEnabled"].as<bool>();
    // Local MQTT and location consent never transfer through backup restore.
    candidate.localMqttEnabled = false;
    candidate.localMqttLocationEnabled = false;
    if (!doc["localMqttHost"].isNull()) candidate.localMqttHost = doc["localMqttHost"].as<String>();
    if (!doc["localMqttPort"].isNull()) candidate.localMqttPort = doc["localMqttPort"].as<uint16_t>();
    if (!doc["localMqttVehicleId"].isNull()) candidate.localMqttVehicleId = doc["localMqttVehicleId"].as<String>();
    if (!doc["localMqttTopicPrefix"].isNull()) candidate.localMqttTopicPrefix = doc["localMqttTopicPrefix"].as<String>();
    if (!doc["localMqttUsername"].isNull()) candidate.localMqttUsername = doc["localMqttUsername"].as<String>();
    if (!doc["localMqttUseClientCertificate"].isNull()) candidate.localMqttUseClientCertificate = doc["localMqttUseClientCertificate"].as<bool>();
    if (!doc["gpsEnabled"].isNull()) candidate.gpsEnabled = doc["gpsEnabled"].as<bool>();
    if (!doc["offlineCacheEnabled"].isNull()) candidate.offlineCacheEnabled = doc["offlineCacheEnabled"].as<bool>();
    if (!doc["abrpApiKey"].isNull()) candidate.abrpApiKey = doc["abrpApiKey"].as<String>();
    if (!doc["abrpUserToken"].isNull()) candidate.abrpUserToken = doc["abrpUserToken"].as<String>();
    if (!doc["onboardingComplete"].isNull()) candidate.onboardingComplete = doc["onboardingComplete"].as<bool>();
    if (!doc["onboardingStep"].isNull()) candidate.onboardingStep = doc["onboardingStep"].as<uint8_t>();
    if (!doc["adminPassword"].isNull()) candidate.adminPassword = doc["adminPassword"].as<String>();
    candidate.wifiSsid.trim();
    candidate.wifi2Ssid.trim();
    candidate.localMqttHost.trim();
    candidate.localMqttVehicleId.trim();
    candidate.localMqttTopicPrefix.trim();
    candidate.localMqttUsername.trim();
    if (candidate.wifiSsid.length() > 32 || candidate.wifiPassword.length() > 63 ||
        candidate.wifi2Ssid.length() > 32 || candidate.wifi2Password.length() > 63 ||
        candidate.abrpApiKey.length() > 192 || candidate.abrpUserToken.length() > 192 ||
        (!candidate.localMqttHost.isEmpty() && candidate.localMqttHost.length() > 253) ||
        (!candidate.localMqttVehicleId.isEmpty() && !validMqttIdentifier(candidate.localMqttVehicleId, 64)) ||
        (!candidate.localMqttTopicPrefix.isEmpty() && !validMqttIdentifier(candidate.localMqttTopicPrefix, 32)) ||
        candidate.localMqttUsername.length() > 128 || candidate.localMqttPort == 0 ||
        candidate.publishIntervalMs < 1000 || candidate.publishIntervalMs > 3600000 ||
        candidate.localMqttPublishIntervalMs < 5000 ||
        candidate.localMqttPublishIntervalMs > 3600000 ||
        candidate.onboardingStep < 1 || candidate.onboardingStep > 7) {
        error = "invalid WiFi, ABRP credentials, or publish interval";
        return false;
    }
    const C6Configuration previous = c6Config;
    c6Config = candidate;
    if (!c6ConfigAdminConfigured()) {
        c6Config = previous;
        error = "local admin password must be 12-63 printable ASCII characters";
        return false;
    }
    c6ConfigSave();
    if (previous.offlineCacheEnabled && !c6Config.offlineCacheEnabled) c6OfflineCachePurge();
    return true;
}

void c6ConfigFactoryReset()
{
    c6OfflineCachePurge();
    preferences.begin(PREFERENCES_NAMESPACE, false);
    preferences.clear();
    preferences.end();
    c6Config = C6Configuration();
}

bool c6ConfigSetCanProfile(size_t channel, DecoderProfile profile)
{
    if (channel >= 2 || decoderProfileFind(profile) == nullptr) {
        return false;
    }
    if (channel == 0 && !c6ConfigCan1ProfileAllowed(profile)) {
        return false;
    }

    if (!c6DualCanSetProfile(channel, profile)) {
        return false;
    }

    if (channel == 0) {
        c6Config.can1Profile = profile;
    } else {
        c6Config.can2Profile = profile;
    }
    c6ConfigSave();
    return true;
}
