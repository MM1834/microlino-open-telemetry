#pragma once

#include <Arduino.h>

class MotAwsIotClient;

void c6RemoteOtaSetup(const String &thingName);
bool c6RemoteOtaHandleAwsMessage(
    MotAwsIotClient &client, const char *topic, const uint8_t *payload,
    unsigned int length);
void c6RemoteOtaLoop(MotAwsIotClient &client, bool connected);
bool c6RemoteOtaPriorityPending();
bool c6RemoteOtaRuntimeEnabled();
bool c6RemoteOtaSetRuntimeEnabled(bool enabled);
String c6RemoteOtaStatusJson();
