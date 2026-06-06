#include "wit_client.h"
#include "../config.h"
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

static WitIntent parse_intent(const String& response) {
    DynamicJsonDocument doc(2048);
    DeserializationError err = deserializeJson(doc, response);

    if (err) {
        Serial.printf("[Wit] JSON parse error: %s\n", err.c_str());
        return INTENT_ERROR;
    }

    if (!doc["intents"].is<JsonArray>() || doc["intents"].size() == 0) {
        Serial.println("[Wit] No intents in response");
        return INTENT_NONE;
    }

    const char* name       = doc["intents"][0]["name"];
    float       confidence = doc["intents"][0]["confidence"];
    const char* text       = doc["text"] | "(unknown)";

    Serial.printf("[Wit] Heard: \"%s\"\n", text);
    Serial.printf("[Wit] Intent: %s (%.0f%%)\n", name, confidence * 100);

    if (confidence < WAKE_THRESHOLD) return INTENT_NONE;

    if (strcmp(name, "lights_on")  == 0) return INTENT_LIGHTS_ON;
    if (strcmp(name, "lights_off") == 0) return INTENT_LIGHTS_OFF;
    if (strcmp(name, "status")     == 0) return INTENT_STATUS;

    Serial.printf("[Wit] Unknown intent: %s\n", name);
    return INTENT_NONE;
}

WitIntent wit_send_audio(const int16_t* buf, size_t num_samples) {
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[Wit] Not connected to Wi-Fi");
        return INTENT_ERROR;
    }

    WiFiClientSecure client;
    client.setInsecure();  // dev mode — skip CA validation

    HTTPClient http;
    if (!http.begin(client, WIT_AI_URL)) {
        Serial.println("[Wit] http.begin() failed");
        return INTENT_ERROR;
    }

    http.addHeader("Authorization", "Bearer " + String(WIT_AI_TOKEN));
    http.addHeader("Content-Type",
        "audio/raw;encoding=signed-integer;bits=16;rate=16000;endian=little");
    http.setTimeout(10000);

    Serial.printf("[Wit] Sending %u bytes...\n", (unsigned)(num_samples * 2));

    int code = http.POST((uint8_t*)buf, num_samples * 2);

    if (code != 200) {
        Serial.printf("[Wit] HTTP error: %d\n", code);
        http.end();
        return INTENT_ERROR;
    }

    String response = http.getString();
    http.end();

    return parse_intent(response);
}
