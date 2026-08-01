// ============================================================
//  wifi_helper.cpp  —  WiFi, NTP ve Tarih/Saat Implementasyonu
// ============================================================
#include "wifi_helper.h"
#include "api_client.h"   // checkServerHealth()
#include <esp_system.h>   // esp_restart()

// ============================================================
//  connectWiFi()  —  WiFi'ye bağlan, zaman aşımı ms
// ============================================================
bool connectWiFi(uint32_t timeoutMs) {
  WiFi.disconnect(true);
  delay(100);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  Serial.print("WiFi baglaniliyor (SSID: " + String(WIFI_SSID) + ")");
  uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED && (millis() - start) < timeoutMs) {
    delay(200);
    Serial.print(".");
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("WiFi OK - IP: " + WiFi.localIP().toString() +
                   "  MAC: " + WiFi.macAddress() +
                   "  RSSI: " + String(WiFi.RSSI()) + " dBm");
    return true;
  }
  Serial.println("WiFi HATA - SSID kontrol edin.");
  return false;
}

// ============================================================
//  setupTime()  —  NTP senkronu (max 20 sn bekle)
// ============================================================
bool setupTime() {
  configTime(GMT_OFFSET_SEC, DST_OFFSET_SEC, NTP_SERVER, NTP_SERVER2, NTP_SERVER3);
  tm ti{};
  Serial.print("NTP bekleniyor");
  for (int i = 0; i < 20; i++) {
    if (getLocalTime(&ti, 1000)) {
      Serial.println(" OK");
      char buf[32];
      strftime(buf, sizeof(buf), "%d.%m.%Y %H:%M:%S", &ti);
      Serial.println("Saat: " + String(buf));
      return true;
    }
    Serial.print(".");
  }
  Serial.println(" BASARISIZ");
  return false;
}

// ============================================================
//  maintainConnectivity()  —  loop'tan non-blocking çağrılır
// ============================================================
void maintainConnectivity() {
  static unsigned long nextWifiRetry   = 0;
  static unsigned long nextTimeRetry   = 0;
  static unsigned long nextHealthCheck = 0;
  unsigned long now = millis();

  // WiFi bağlantısı kesilmişse yeniden dene
  if (WiFi.status() != WL_CONNECTED && now >= nextWifiRetry) {
    showStatus("Wi-Fi yok — yeniden deneniyor...", COLOR_BAD);
    if (connectWiFi(5000)) {
      showStatus("Wi-Fi OK: " + WiFi.localIP().toString(), COLOR_GOOD);
      nextTimeRetry = 0;   // Hemen NTP dene
    }
    nextWifiRetry = now + 15000;   // 15 sn sonra tekrar
  }

  // NTP senkronu — WiFi varsa ve saat hazır değilse
  if (WiFi.status() == WL_CONNECTED && !timeReady && now >= nextTimeRetry) {
    showStatus("NTP senkron deneniyor...", COLOR_WARN);
    timeReady = setupTime();
    showStatus(timeReady ? "Saat senkron OK" : "Saat senkron BASARISIZ",
               timeReady ? COLOR_GOOD : COLOR_BAD);
    nextTimeRetry = now + 15000;
  }

  // PC sunucu — periyodik canlılık kontrolü (hem yukarı hem aşağı geçişi yakalar)
  if (WiFi.status() == WL_CONNECTED && now >= nextHealthCheck) {
    bool wasAvailable = serverAvailable;
    serverAvailable = checkServerHealth();
    if (serverAvailable != wasAvailable) {
      showStatus(serverAvailable ? "Sunucu: baglanti kuruldu" : "Sunucu: baglanti yok",
                 serverAvailable ? COLOR_GOOD : COLOR_BAD);
    }
    nextHealthCheck = now + 20000;   // 20 sn'de bir
  }

  // Gece 03:00'te otomatik yeniden başlat (heap fragmentation önleme)
  // Saat senkron varsa ve 03:00-03:00:14 penceresindeyse bir kez çalıştır
  if (timeReady) {
    static unsigned long lastAutoRestart = 0;
    tm ti{};
    if (getLocalTime(&ti, 0)
        && ti.tm_hour == 3 && ti.tm_min == 0 && ti.tm_sec < 15
        && (now - lastAutoRestart) > 60000UL) {   // aynı pencerede tekrar başlamasın
      lastAutoRestart = now;
      Serial.println("[AUTO-RESTART] Gece 03:00 otomatik yeniden baslatma");
      delay(200);
      esp_restart();
    }
  }
}

// ============================================================
//  Tarih/Saat Yardımcı Fonksiyonlar
// ============================================================
String twoDigits(int v) {
  char buf[3]; snprintf(buf, sizeof(buf), "%02d", v); return String(buf);
}

String dateYYYYMMDD(const tm &ti) {
  char buf[11];
  snprintf(buf, sizeof(buf), "%04d-%02d-%02d", ti.tm_year + 1900, ti.tm_mon + 1, ti.tm_mday);
  return String(buf);
}

String dateDDMMYYYY(const tm &ti) {
  char buf[11];
  snprintf(buf, sizeof(buf), "%02d.%02d.%04d", ti.tm_mday, ti.tm_mon + 1, ti.tm_year + 1900);
  return String(buf);
}

String timeHHMM(const tm &ti) {
  char buf[6];
  snprintf(buf, sizeof(buf), "%02d:%02d", ti.tm_hour, ti.tm_min);
  return String(buf);
}

// ============================================================
//  isoTimestamp()  —  PC API'sine gönderilen ISO 8601 zaman damgası
//  Türkiye sabit UTC+3 (DST yok) kullanıldığından ofset sabit yazılır.
// ============================================================
String isoTimestamp(const tm &ti) {
  char buf[26];
  snprintf(buf, sizeof(buf), "%04d-%02d-%02dT%02d:%02d:%02d+03:00",
           ti.tm_year + 1900, ti.tm_mon + 1, ti.tm_mday,
           ti.tm_hour, ti.tm_min, ti.tm_sec);
  return String(buf);
}
