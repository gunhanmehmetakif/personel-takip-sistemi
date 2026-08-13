// ============================================================
//  api_client.cpp  —  PC Uygulaması API İstemcisi Implementasyonu
//
//  Tüm HTTP istekleri tek bir noktadan (apiRequest) geçer; böylece
//  zaman aşımı / header / log ayarları tek yerde tutulur.
// ============================================================
#include "api_client.h"
#include "wifi_helper.h"
#include "settings.h"     // ayarlar.apiBaseUrl / apiKey — v5: sunucu bilgileri
                          // artık config.h'de değil, NVS'te (kurulum portali)
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>

static const char* SCAN_PATH   = "/api/v1/scan";
static const char* HEALTH_PATH = "/api/v1/health";

// ============================================================
//  doRequest()  —  Ortak HTTP gövdesi
//  Taşıma katmanı (düz TCP / TLS) dışarıdan verilir.
//    body == nullptr -> GET, aksi halde POST
//  Dönüş: HTTPClient kodu (200 = başarılı, negatif = HTTPC_ERROR_*)
// ============================================================
static int doRequest(WiFiClient &client, const char* path, const String* body,
                     String* respOut, uint32_t readTimeoutMs) {
  HTTPClient http;

  if (!http.begin(client, ayarlar.apiBaseUrl + path)) {
    Serial.printf("[API] %s -> begin() basarisiz (URL hatali?)\n", path);
    return HTTPC_ERROR_CONNECTION_REFUSED;
  }

  // Bağlantı kurma ve yanıt okuma AYRI zaman aşımlarıdır.
  // setTimeout() yalnızca okumayı kapsar; bağlantı için setConnectTimeout()
  // çağrılmazsa çekirdeğin varsayılanı (5000 ms) kullanılır.
  http.setConnectTimeout((int32_t)API_CONNECT_TIMEOUT_MS);
  http.setTimeout((uint16_t)readTimeoutMs);
  http.addHeader("X-API-Key", ayarlar.apiKey);

  const unsigned long t0 = millis();
  int code;
  if (body) {
    http.addHeader("Content-Type", "application/json");
    code = http.POST(*body);
  } else {
    code = http.GET();
  }

  if (code == HTTP_CODE_OK && respOut) *respOut = http.getString();
  http.end();

  // Teşhis satırı — sorun tekrarlarsa seri monitörden anında görülsün.
  // heap değeri turlar boyunca stabil kalmalı; sürekli düşüyorsa sızıntı var.
  Serial.printf("[API] %s -> %d (%lu ms, heap %u)\n",
                path, code, millis() - t0, (unsigned)ESP.getFreeHeap());
  return code;
}

// ============================================================
//  apiRequest()  —  Taşıma katmanını seçer, isteği çalıştırır
//  Kayıtlı adres "https://" ile başlıyorsa TLS, aksi halde düz TCP.
//  Protokol yalnızca kurulum portalinden girilen adrese bağlıdır;
//  değiştirmek için yeniden derlemek gerekmez.
// ============================================================
static int apiRequest(const char* path, const String* body,
                      String* respOut, uint32_t readTimeoutMs) {
  if (ayarlar.apiBaseUrl.isEmpty()) {
    Serial.println("[API] Sunucu adresi ayarlanmamis — kurulum yapilmamis");
    return HTTPC_ERROR_CONNECTION_REFUSED;
  }

  if (ayarlar.apiBaseUrl.startsWith("https:")) {
    WiFiClientSecure tls;
    // Yerel ağda self-signed sertifika; CA zinciri yok, doğrulama atlanır.
    tls.setInsecure();
    // DİKKAT: bu fonksiyon SANİYE alır (çekirdek içinde *1000 yapılıyor).
    // Varsayılanı 120 sn'dir — ayarlanmazsa takılan bir el sıkışma ana
    // döngüyü 2 dakika bloklar, bu sürede kart okunmaz ve ekran donar.
    tls.setHandshakeTimeout(API_HANDSHAKE_TIMEOUT_S);
    return doRequest(tls, path, body, respOut, readTimeoutMs);
  }

  WiFiClient plain;
  return doRequest(plain, path, body, respOut, readTimeoutMs);
}

// ============================================================
//  isSafeToRetry()  —  Tekrar denemek güvenli mi?
//
//  SADECE isteğin sunucuya HİÇ ulaşmadığı kesin olan hatalar true döner.
//  Diğerlerinde (-3 SEND_PAYLOAD_FAILED, -5 CONNECTION_LOST,
//  -11 READ_TIMEOUT) sunucu isteği işlemiş olabilir; tekrar göndermek
//  personele ikinci bir giriş/çıkış kaydı yazdırır. Sunucuda aynı isteği
//  iki kez işlememe (idempotency) desteği olmadığı için bu ayrım şarttır.
// ============================================================
static bool isSafeToRetry(int code) {
  return code == HTTPC_ERROR_CONNECTION_REFUSED ||   // -1  bağlantı kurulamadı
         code == HTTPC_ERROR_SEND_HEADER_FAILED ||   // -2  header gönderilemedi
         code == HTTPC_ERROR_NOT_CONNECTED;          // -4  bağlantı yok
}

// ============================================================
//  sendScan()  —  UID + zaman damgasını PC'ye gönder, sonucu al
// ============================================================
ScanResult sendScan(const String &uid, const tm &ti) {
  ScanResult res{};   // success=false, birthday=false, string alanlar bos

  if (WiFi.status() != WL_CONNECTED) {
    serverAvailable = false;   // ekran "Sunucu OK" derken okuma patlamasın
    return res;
  }

  JsonDocument reqDoc;
  reqDoc["uid"]       = uid;
  reqDoc["timestamp"] = isoTimestamp(ti);
  String body;
  serializeJson(reqDoc, body);

  String payload;
  int code = apiRequest(SCAN_PATH, &body, &payload, API_TIMEOUT_MS);

  if (isSafeToRetry(code)) {
    Serial.println("[API] /scan tekrar deneniyor (istek sunucuya ulasmadi)");
    delay(300);
    code = apiRequest(SCAN_PATH, &body, &payload, API_TIMEOUT_MS);
  }

  if (code != HTTP_CODE_OK) {
    serverAvailable = false;
    return res;
  }

  JsonDocument respDoc;   // ArduinoJson 7: elastik, sabit kapasite taşması yok
  DeserializationError err = deserializeJson(respDoc, payload);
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
  deferHealthCheck();   // okuma zaten canlılığı kanıtladı, ayrıca yoklama gereksiz
  return res;
}

// ============================================================
//  checkServerHealth()  —  GET /api/v1/health
// ============================================================
bool checkServerHealth() {
  if (WiFi.status() != WL_CONNECTED) return false;

  int code = apiRequest(HEALTH_PATH, nullptr, nullptr, HEALTH_TIMEOUT_MS);
  deferHealthCheck();   // deneme yapıldı — sonuç ne olursa olsun sayacı sıfırla
  return (code == HTTP_CODE_OK);
}
