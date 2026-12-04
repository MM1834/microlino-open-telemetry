#include "c6_tpms.h"

#ifdef MOT_TPMS

#include <cstring>

#include "c6_config.h"

namespace {
constexpr size_t kMaximumSensors = 8;
// A sensor must be observed once after every adapter boot. Afterwards retain
// its last qualified value in RAM: current for ten minutes, visibly stale for
// the remainder of one hour, then unavailable. Nothing is restored from NVS.
constexpr uint32_t kCurrentMs = 10U * 60U * 1000U;
constexpr uint32_t kRetainedMs = 60U * 60U * 1000U;
constexpr uint32_t kPairingWindowMs = 120000;

enum class TpmsProtocol : uint8_t { Wicarlink00ac, Wicarlink0100 };

struct DecodedTpms {
    TpmsProtocol protocol;
    char sensorId[7];
    uint16_t pressureKpa;
    int8_t temperatureC;
    bool temperatureValid;
    uint8_t recordType;
    uint8_t factoryPosition;
};

struct TpmsSensorState {
    bool occupied;
    TpmsProtocol protocol;
    char sensorId[7];
    char name[32];
    char address[24];
    uint16_t pressureKpa;
    int8_t temperatureC;
    bool temperatureValid;
    uint8_t recordType;
    uint8_t factoryPosition;
    int rssi;
    uint32_t lastSeenMs;
    uint32_t frames;
};

TpmsSensorState sensors[kMaximumSensors]{};
uint32_t advertisements = 0;
uint32_t decodedFrames = 0;
uint32_t rejectedFrames = 0;
char lastRejectedHex[49] = "";
bool pairingActive = false;
uint32_t pairingStartedMs = 0;
portMUX_TYPE stateMux = portMUX_INITIALIZER_UNLOCKED;

const char *protocolName(TpmsProtocol protocol)
{
    return protocol == TpmsProtocol::Wicarlink00ac ? "wicarlink-00ac" : "wicarlink-0100";
}

const char *bindingProtocol(TpmsProtocol protocol)
{
    return protocol == TpmsProtocol::Wicarlink00ac ? "tpms-00ac" : "tpms-0100";
}

const char *wheelName(size_t index)
{
    static constexpr const char *names[] = {
        "front-left", "front-right", "rear-left", "rear-right",
    };
    return index < 4 ? names[index] : "unknown";
}

C6LocalPeripheralSlot wheelSlot(size_t index)
{
    return static_cast<C6LocalPeripheralSlot>(
        static_cast<uint8_t>(C6LocalPeripheralSlot::TyreFrontLeft) + index);
}

bool pairingIsActive(uint32_t now)
{
    if (pairingActive && now - pairingStartedMs >= kPairingWindowMs)
        pairingActive = false;
    return pairingActive;
}

void formatId(char output[7], uint8_t first, uint8_t second, uint8_t third)
{
    snprintf(output, 7, "%02X%02X%02X", first, second, third);
}

bool decode00ac(const uint8_t *bytes, size_t length, DecodedTpms &decoded)
{
    // Arduino includes the little-endian company identifier AC 00 before the
    // 15-byte payload that Bleak exposes separately on macOS.
    if (!bytes || length != 17 || bytes[0] != 0xAC || bytes[1] != 0x00) return false;
    const uint8_t *payload = bytes + 2;
    if (payload[6] > 1) return false;
    const uint16_t pressureRaw = payload[1] + (payload[6] ? 256U : 0U);
    const float pressureKpa = static_cast<float>(pressureRaw) * 3.144F;
    if (pressureKpa < 0.0F || pressureKpa > 1300.0F) return false;
    decoded.protocol = TpmsProtocol::Wicarlink00ac;
    formatId(decoded.sensorId, payload[14], payload[13], payload[12]);
    decoded.pressureKpa = static_cast<uint16_t>(pressureKpa + 0.5F);
    decoded.temperatureC = static_cast<int8_t>(payload[2]) - 55;
    decoded.temperatureValid = true;
    decoded.recordType = payload[3];
    decoded.factoryPosition = 0;
    return true;
}

bool decode0100(const uint8_t *bytes, size_t length, DecodedTpms &decoded)
{
    // Arduino includes company identifier 00 01 before this family's 16-byte
    // payload. Positions 1..4 are encoded as 80..83 in the first payload byte.
    if (!bytes || length != 18 || bytes[0] != 0x00 || bytes[1] != 0x01) return false;
    const uint8_t *payload = bytes + 2;
    if (payload[0] < 0x80 || payload[0] > 0x83 ||
        payload[1] != 0xEA || payload[2] != 0xCA || payload[8] > 0x03) return false;
    const uint16_t pressureDeciKpa =
        static_cast<uint16_t>(payload[10]) |
        (static_cast<uint16_t>(payload[11]) << 8);
    const uint16_t pressureKpa =
        static_cast<uint16_t>((pressureDeciKpa + 5U) / 10U);
    if (pressureKpa > 1300U) return false;
    decoded.protocol = TpmsProtocol::Wicarlink0100;
    formatId(decoded.sensorId, payload[3], payload[4], payload[5]);
    // Vehicle-wheel captures confirm that the transmitted 0.1 kPa value is
    // already gauge pressure. Do not subtract atmospheric pressure again.
    decoded.pressureKpa = pressureKpa;
    decoded.recordType = payload[8];
    decoded.factoryPosition = static_cast<uint8_t>(payload[0] - 0x80 + 1);
    decoded.temperatureValid = payload[8] == 0x02 || payload[8] == 0x03;
    decoded.temperatureC = payload[8] == 0x02
        ? static_cast<int8_t>(payload[7]) - 55
        : static_cast<int8_t>(payload[7]);
    return true;
}

TpmsSensorState *findOrAllocate(const DecodedTpms &decoded)
{
    TpmsSensorState *empty = nullptr;
    TpmsSensorState *oldest = &sensors[0];
    for (auto &sensor : sensors) {
        if (sensor.occupied && sensor.protocol == decoded.protocol &&
            strcmp(sensor.sensorId, decoded.sensorId) == 0) return &sensor;
        if (!sensor.occupied && !empty) empty = &sensor;
        if (sensor.lastSeenMs < oldest->lastSeenMs) oldest = &sensor;
    }
    return empty ? empty : oldest;
}

String jsonEscape(const char *value)
{
    String escaped;
    for (const char *cursor = value; cursor && *cursor; ++cursor) {
        if (*cursor == '\\' || *cursor == '"') escaped += '\\';
        if (static_cast<uint8_t>(*cursor) >= 0x20) escaped += *cursor;
    }
    return escaped;
}

String hexBytes(const String &value)
{
    static constexpr char digits[] = "0123456789ABCDEF";
    String out;
    const size_t length = min<size_t>(value.length(), 24);
    out.reserve(length * 2);
    for (size_t index = 0; index < length; ++index) {
        const uint8_t byte = static_cast<uint8_t>(value.charAt(index));
        out += digits[byte >> 4];
        out += digits[byte & 0x0F];
    }
    return out;
}
}  // namespace

void c6TpmsSetup()
{
    Serial.println("TPMS passive diagnostic ready: Wicarlink 0x00AC and 0x0100");
}

void c6TpmsLoop()
{
    portENTER_CRITICAL(&stateMux);
    pairingIsActive(millis());
    portEXIT_CRITICAL(&stateMux);
}

bool c6TpmsDecodeAdvertisement(const String &manufacturerData, const String &name,
                               const String &address, int rssi, bool advertisesFbb0)
{
    portENTER_CRITICAL(&stateMux);
    ++advertisements;
    portEXIT_CRITICAL(&stateMux);
    if (manufacturerData.isEmpty()) return false;

    DecodedTpms decoded{};
    const auto *bytes = reinterpret_cast<const uint8_t *>(manufacturerData.c_str());
    const bool recognized = decode00ac(bytes, manufacturerData.length(), decoded) ||
        decode0100(bytes, manufacturerData.length(), decoded);
    if (!recognized) {
        if (advertisesFbb0) {
            const String hex = hexBytes(manufacturerData);
            bool printRejected = false;
            portENTER_CRITICAL(&stateMux);
            ++rejectedFrames;
            printRejected = strcmp(lastRejectedHex, hex.c_str()) != 0;
            strlcpy(lastRejectedHex, hex.c_str(), sizeof(lastRejectedHex));
            portEXIT_CRITICAL(&stateMux);
            if (printRejected) {
                Serial.printf("TPMS FBB0 unrecognized: address=%s name=%s rssi=%d manufacturerLen=%u manufacturer=%s\n",
                              address.c_str(), name.isEmpty() ? "-" : name.c_str(), rssi,
                              static_cast<unsigned>(manufacturerData.length()), hex.c_str());
            }
        }
        return false;
    }

    bool changed = false;
    portENTER_CRITICAL(&stateMux);
    TpmsSensorState *sensor = findOrAllocate(decoded);
    changed = !sensor->occupied || sensor->pressureKpa != decoded.pressureKpa ||
        sensor->temperatureValid != decoded.temperatureValid ||
        (decoded.temperatureValid && sensor->temperatureC != decoded.temperatureC) ||
        sensor->recordType != decoded.recordType;
    sensor->occupied = true;
    sensor->protocol = decoded.protocol;
    strlcpy(sensor->sensorId, decoded.sensorId, sizeof(sensor->sensorId));
    strlcpy(sensor->name, name.c_str(), sizeof(sensor->name));
    strlcpy(sensor->address, address.c_str(), sizeof(sensor->address));
    sensor->pressureKpa = decoded.pressureKpa;
    sensor->temperatureC = decoded.temperatureC;
    sensor->temperatureValid = decoded.temperatureValid;
    sensor->recordType = decoded.recordType;
    sensor->factoryPosition = decoded.factoryPosition;
    sensor->rssi = rssi;
    sensor->lastSeenMs = millis();
    ++sensor->frames;
    ++decodedFrames;
    portEXIT_CRITICAL(&stateMux);

    if (changed) {
        Serial.printf("TPMS decoded: protocol=%s id=%s name=%s address=%s rssi=%d pressure=%u kPa temperature=",
                      protocolName(decoded.protocol), decoded.sensorId,
                      name.isEmpty() ? "-" : name.c_str(), address.c_str(), rssi,
                      static_cast<unsigned>(decoded.pressureKpa));
        if (decoded.temperatureValid) Serial.printf("%d C", decoded.temperatureC);
        else Serial.print("-");
        Serial.printf(" record=0x%02X factoryPosition=%u\n",
                      static_cast<unsigned>(decoded.recordType),
                      static_cast<unsigned>(decoded.factoryPosition));
    }
    return true;
}

String c6TpmsStatusJson()
{
    String out = "{\"enabled\":true,\"advertisements\":" + String(advertisements) +
        ",\"decodedFrames\":" + String(decodedFrames) +
        ",\"rejectedFrames\":" + String(rejectedFrames) + ",\"sensors\":[";
    const uint32_t now = millis();
    bool first = true;
    portENTER_CRITICAL(&stateMux);
    for (const auto &sensor : sensors) {
        if (!sensor.occupied) continue;
        if (!first) out += ',';
        first = false;
        const uint32_t ageMs = now - sensor.lastSeenMs;
        out += "{\"protocol\":\"" + String(protocolName(sensor.protocol)) +
            "\",\"id\":\"" + jsonEscape(sensor.sensorId) +
            "\",\"name\":\"" + jsonEscape(sensor.name) +
            "\",\"address\":\"" + jsonEscape(sensor.address) +
            "\",\"pressureKpa\":" + String(sensor.pressureKpa) +
            ",\"temperatureValid\":" + String(sensor.temperatureValid ? "true" : "false") +
            ",\"temperatureC\":" + String(sensor.temperatureC) +
            ",\"recordType\":" + String(sensor.recordType) +
            ",\"factoryPosition\":" + String(sensor.factoryPosition) +
            ",\"rssi\":" + String(sensor.rssi) +
            ",\"ageMs\":" + String(ageMs) +
            ",\"fresh\":" + String(ageMs <= kCurrentMs ? "true" : "false") +
            ",\"retained\":" + String(ageMs <= kRetainedMs ? "true" : "false") +
            ",\"frames\":" + String(sensor.frames) + "}";
    }
    portEXIT_CRITICAL(&stateMux);
    out += "]}";
    return out;
}

String c6TpmsProvisioningJson()
{
    const uint32_t now = millis();
    bool active;
    uint32_t started;
    portENTER_CRITICAL(&stateMux);
    active = pairingIsActive(now);
    started = pairingStartedMs;
    portEXIT_CRITICAL(&stateMux);
    const uint32_t elapsed = active ? now - started : 0;
    String out = "{\"pairing\":{\"active\":" + String(active ? "true" : "false") +
        ",\"remainingSeconds\":" +
        String(active && elapsed < kPairingWindowMs ?
            (kPairingWindowMs - elapsed) / 1000U : 0U) + ",\"candidates\":[";
    bool first = true;
    portENTER_CRITICAL(&stateMux);
    for (const auto &sensor : sensors) {
        if (!sensor.occupied || sensor.lastSeenMs < started) continue;
        if (!first) out += ',';
        first = false;
        out += "{\"address\":\"" + jsonEscape(sensor.address) +
            "\",\"protocol\":\"" + String(bindingProtocol(sensor.protocol)) +
            "\",\"id\":\"" + jsonEscape(sensor.sensorId) +
            "\",\"name\":\"" + jsonEscape(sensor.name) +
            "\",\"pressureKpa\":" + String(sensor.pressureKpa) +
            ",\"temperatureValid\":" + String(sensor.temperatureValid ? "true" : "false") +
            ",\"temperatureC\":" + String(sensor.temperatureC) +
            ",\"factoryPosition\":" + String(sensor.factoryPosition) +
            ",\"rssi\":" + String(sensor.rssi) +
            ",\"ageMs\":" + String(now - sensor.lastSeenMs) + "}";
    }
    portEXIT_CRITICAL(&stateMux);
    out += "]},\"bindings\":[";
    for (size_t index = 0; index < 4; ++index) {
        if (index) out += ',';
        const auto &binding = c6ConfigLocalPeripheral(wheelSlot(index));
        out += "{\"wheel\":\"" + String(wheelName(index)) +
            "\",\"assigned\":" + String(binding.address.isEmpty() ? "false" : "true") +
            ",\"address\":\"" + jsonEscape(binding.address.c_str()) +
            "\",\"protocol\":\"" + jsonEscape(binding.protocol.c_str()) + "\"}";
    }
    out += "]}";
    return out;
}

void c6TpmsPairingBegin()
{
    portENTER_CRITICAL(&stateMux);
    memset(sensors, 0, sizeof(sensors));
    pairingActive = true;
    pairingStartedMs = millis();
    portEXIT_CRITICAL(&stateMux);
}

void c6TpmsPairingCancel()
{
    portENTER_CRITICAL(&stateMux);
    pairingActive = false;
    portEXIT_CRITICAL(&stateMux);
}

bool c6TpmsPairingBind(uint8_t wheelIndex, const String &addressValue,
                       const String &protocolValue, String &error)
{
    if (wheelIndex >= 4) { error = "invalid wheel slot"; return false; }
    String address = addressValue;
    String protocol = protocolValue;
    address.trim(); address.toLowerCase();
    protocol.trim(); protocol.toLowerCase();
    bool found = false;
    portENTER_CRITICAL(&stateMux);
    if (pairingIsActive(millis())) {
        for (const auto &sensor : sensors) {
            if (sensor.occupied && address.equalsIgnoreCase(sensor.address) &&
                protocol.equalsIgnoreCase(bindingProtocol(sensor.protocol)) &&
                sensor.lastSeenMs >= pairingStartedMs) {
                found = true;
                break;
            }
        }
    }
    portEXIT_CRITICAL(&stateMux);
    if (!found) {
        error = "candidate was not observed in the active local pairing window";
        return false;
    }
    for (size_t index = 0; index < 4; ++index) {
        if (index == wheelIndex) continue;
        const auto &other = c6ConfigLocalPeripheral(wheelSlot(index));
        if (address.equalsIgnoreCase(other.address)) {
            error = "sensor is already assigned to another wheel";
            return false;
        }
    }
    if (!c6ConfigSetLocalPeripheral(wheelSlot(wheelIndex), address, protocol)) {
        error = "invalid TPMS identity";
        return false;
    }
    return true;
}

bool c6TpmsPairingUnbind(uint8_t wheelIndex, String &error)
{
    if (wheelIndex >= 4) { error = "invalid wheel slot"; return false; }
    c6ConfigClearLocalPeripheral(wheelSlot(wheelIndex));
    return true;
}

C6TpmsSnapshot c6TpmsSnapshot()
{
    C6TpmsSnapshot snapshot{};
    String addresses[4];
    String protocols[4];
    for (size_t index = 0; index < 4; ++index) {
        const auto &binding = c6ConfigLocalPeripheral(wheelSlot(index));
        addresses[index] = binding.address;
        protocols[index] = binding.protocol;
    }
    const uint32_t now = millis();
    portENTER_CRITICAL(&stateMux);
    for (size_t wheel = 0; wheel < 4; ++wheel) {
        if (addresses[wheel].isEmpty()) continue;
        for (const auto &sensor : sensors) {
            if (!sensor.occupied || !addresses[wheel].equalsIgnoreCase(sensor.address) ||
                !protocols[wheel].equalsIgnoreCase(bindingProtocol(sensor.protocol))) continue;
            const uint32_t ageMs = now - sensor.lastSeenMs;
            if (ageMs > kRetainedMs || sensor.pressureKpa > 500U) break;
            auto &target = snapshot.wheels[wheel];
            target.valid = true;
            target.stale = ageMs > kCurrentMs;
            target.pressureKpa = sensor.pressureKpa;
            target.temperatureValid = sensor.temperatureValid;
            target.temperatureC = sensor.temperatureC;
            target.sourceAgeSeconds = ageMs / 1000U;
            if (sensor.pressureKpa <= 170U) snapshot.lowPressureAlarm = true;
            else if (sensor.pressureKpa > 200U) snapshot.highPressureWarning = true;
            break;
        }
    }
    portEXIT_CRITICAL(&stateMux);
    return snapshot;
}

void c6TpmsPrintStatus()
{
    Serial.println("TPMS: " + c6TpmsStatusJson());
}

bool c6TpmsDiagnosticEnabled() { return true; }

#else

void c6TpmsSetup() {}
void c6TpmsLoop() {}
bool c6TpmsDecodeAdvertisement(const String &, const String &, const String &, int, bool) { return false; }
String c6TpmsStatusJson() { return "{\"enabled\":false}"; }
String c6TpmsProvisioningJson() { return "{\"error\":\"TPMS unavailable\"}"; }
void c6TpmsPairingBegin() {}
void c6TpmsPairingCancel() {}
bool c6TpmsPairingBind(uint8_t, const String &, const String &, String &error) { error = "TPMS unavailable"; return false; }
bool c6TpmsPairingUnbind(uint8_t, String &error) { error = "TPMS unavailable"; return false; }
C6TpmsSnapshot c6TpmsSnapshot() { return C6TpmsSnapshot{}; }
void c6TpmsPrintStatus() { Serial.println("TPMS diagnostic is not included in this firmware build"); }
bool c6TpmsDiagnosticEnabled() { return false; }

#endif
