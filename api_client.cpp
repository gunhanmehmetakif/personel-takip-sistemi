// ============================================================
//  api_client.cpp  —  PC Uygulaması API İstemcisi Implementasyonu
// ============================================================
#include "api_client.h"
#include "wifi_helper.h"
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>

static const char* SCAN_PATH   = "/api/v1/scan";
static const char* HEALTH_PATH = "/api/v1/health";

// PC uygulaması yerel ağda kendi imzaladığı (self-signed) bir HTTPS
// sertifikası kullanıyor; CA zinciri yok, bu yüzden sertifika doğrulaması
// atlanır (setInsecure). Bu, sadece güvenilir yerel ağ içindir.

// ============================================================
//  sendScan()  —  UID + zaman damgasını PC'ye gönder, sonucu al
// ============================================================
ScanResult sendScan(const String &uid, const tm &ti) {
  ScanResult res{};   // success=false, birthday=false, string alanlar bos

  if (WiFi.status() != WL_CONNECTED) return res;

  WiFiClientSecure client;
  client.setInsecure();   // self-signed sertifika — yerel ağ, CA kontrolü yok

  HTTPClient http;
  http.setTimeout(API_TIMEOUT_MS);
  http.begin(client, String(API_BASE_URL) + SCAN_PATH);
  http.addHeader("Content-Type", "application/json");
  http.addHeader("X-API-Key", API_KEY);

  StaticJsonDocument<128> reqDoc;
  reqDoc["uid"]       = uid;
  reqDoc["timestamp"] = isoTimestamp(ti);
  String body;
  serializeJson(reqDoc, body);

  int httpCode = http.POST(body);
  if (httpCode != 200) {
    Serial.printf("[API] /scan HTTP hata: %d\n", httpCode);
    http.end();
    serverAvailable = false;
    return res;
  }

  StaticJsonDocument<256> respDoc;
  DeserializationError err = deserializeJson(respDoc, http.getString());
  http.end();

  if (err) {
    Serial.println("[API] /scan yanit JSON hatasi: " + String(err.c_str()));
    serverAvailable = false;
    return res;
  }

  res.success  = true;
  res.status   = String((const char*)(respDoc["status"]   | ""));
  res.name     = String((const char*)(respDoc["name"]     | ""));
  res.action   = String((const char*)(respDoc["action"]   | ""));
  res.birthday = respDoc["birthday"] | false;

  serverAvailable = true;
  return res;
}

// ============================================================
//  checkServerHealth()  —  GET /api/v1/health
// ============================================================
bool checkServerHealth() {
  if (WiFi.status() != WL_CONNECTED) return false;

  WiFiClientSecure client;
  client.setInsecure();   // self-signed sertifika — yerel ağ, CA kontrolü yok

  HTTPClient http;
  http.setTimeout(API_TIMEOUT_MS);
  http.begin(client, String(API_BASE_URL) + HEALTH_PATH);
  http.addHeader("X-API-Key", API_KEY);

  int httpCode = http.GET();
  http.end();
  return (httpCode == 200);
}
