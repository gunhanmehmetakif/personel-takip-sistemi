// ============================================================
//  lcd.ino  —  ESP32 RFID Personel Takip Sistemi — Ana Dosya
//
//  Modüler Yapı:
//    config.h          → Tüm sabitler ve pin tanımları
//    globals.h/.cpp    → Global nesneler ve değişkenler
//    display.h/.cpp    → TFT ekran fonksiyonları
//    audio.h/.cpp      → Hoparlör/ses fonksiyonları
//    led.h             → LED kontrol yardımcıları (inline)
//    rfid.h/.cpp       → RFID okuyucu fonksiyonları + sağlık monitörü
//    text_utils.h/.cpp → Türkçe→ASCII dönüştürme
//    api_client.h/.cpp → PC uygulaması ile HTTP API iletişimi (bkz. API.md)
//    wifi_helper.h/.cpp→ WiFi bağlantısı, NTP, tarih yardımcıları
//
//  v3: Personel eşleme, yetki kontrolü, giriş/çıkış sayacı ve kayıt
//  tutma artık yerel ağdaki bir PC uygulamasında yapılıyor. ESP32
//  sadece kart okuma + ekran/ses/LED geri bildirimi + API isteği
//  sağlayan bir istemci. SD kart yok; PC'ye ulaşılamazsa okuma
//  kaybolur (bkz. API.md).
// ============================================================

#include "config.h"
#include "globals.h"
#include "display.h"
#include "audio.h"
#include "led.h"
#include "rfid.h"
#include "text_utils.h"
#include "api_client.h"
#include "wifi_helper.h"

// ============================================================
//  setup()  —  Bir kez çalışır
// ============================================================
void setup() {
  Serial.begin(115200);
  delay(400);
  Serial.println("\n=== PERSONEL TAKIP SISTEMI BASLIYOR ===");

  // TFT ekran başlat
  tft.init();
  tft.setRotation(1);
  tft.fillScreen(COLOR_BG);

  // Hoparlör ve LED pinleri
  pinMode(SPEAKER_PIN, OUTPUT);
  digitalWrite(SPEAKER_PIN, LOW);
  if (LED_GREEN_PIN >= 0) pinMode(LED_GREEN_PIN, OUTPUT);
  if (LED_RED_PIN   >= 0) pinMode(LED_RED_PIN,   OUTPUT);

  // Kullanılmayan SD kart modülünü SPI hattından çek.
  // SPI.begin()'DEN ÖNCE yapılmalı — modül hiçbir zaman hattı sürmesin.
  pinMode(UNUSED_SD_CS_PIN, OUTPUT);
  digitalWrite(UNUSED_SD_CS_PIN, HIGH);

  // SPI başlat
  SPI.begin();

  // RFID başlat
  initRFID();

  // Açılış melodisi
  playStartupSound();

  // WiFi bağlan
  showStatus("Wi-Fi baglaniyor...");
  if (connectWiFi()) {
    showStatus("Wi-Fi OK: " + WiFi.localIP().toString(), COLOR_GOOD);

    // NTP saat senkronu
    timeReady = setupTime();
    showStatus(timeReady ? "Saat senkron OK" : "Saat BASARISIZ - tekrar denenecek",
               timeReady ? COLOR_GOOD : COLOR_BAD);
    if (!timeReady) playErrorSound();

    // PC sunucu canlılık kontrolü
    showStatus("Sunucu kontrol ediliyor...");
    serverAvailable = checkServerHealth();
    showStatus(serverAvailable ? "Sunucu: baglanti OK" : "Sunucu: baglanti yok",
               serverAvailable ? COLOR_GOOD : COLOR_BAD);
  } else {
    showStatus("Wi-Fi HATA - tekrar denenecek", COLOR_BAD);
    playErrorSound();
  }

  // Ana ekranı çiz
  drawInterface();

  Serial.println("=========================");
  Serial.println("Sistem hazir!");
  Serial.println("  WiFi   : " + String(WiFi.isConnected() ? WiFi.localIP().toString() : String("YOK")));
  Serial.println("  NTP    : " + String(timeReady ? "OK" : "YOK"));
  Serial.println("  Sunucu : " + String(serverAvailable ? "OK" : "YOK"));
  Serial.println("=========================");
}

// ============================================================
//  loop()  —  Sürekli çalışır
// ============================================================
void loop() {
  // WiFi / NTP / PC sunucu bağlantısını non-blocking sürdür
  maintainConnectivity();

  // Ekranı sadece değiştiğinde güncelle
  checkAndUpdateDisplay();

  // RC522 sağlık monitörü — RFID_HEALTH_MS aralığında firmware doğrula
  static unsigned long lastHealthCheck = 0;
  unsigned long now = millis();
  if (now - lastHealthCheck >= RFID_HEALTH_MS) {
    lastHealthCheck = now;
    rfidEnsureHealthy();
  }

  // Yeni kart var mı?
  if (!rfid.PICC_IsNewCardPresent()) { delay(15); return; }
  if (!rfid.PICC_ReadCardSerial())   { delay(15); return; }

  // UID ve kart tipi
  String cardUID  = formatUID(rfid);
  String cardType = getCardType(rfid.PICC_GetType(rfid.uid.sak));
  Serial.println("Kart: " + cardUID + " (" + cardType + ")");

  // Saat zorunlu — yoksa kart reddet
  tm nowTI{};
  if (!getLocalTime(&nowTI, 500)) {
    Serial.println("[UYARI] Saat yok - kayit atlandi");
    showStatus("Saat yok - kayit YOK", COLOR_BAD);
    playErrorSound();
    haltRFID();
    delay(800);
    return;
  }

  // Admin UID → IP göster (PC'ye hiç sorulmaz — yerel tanı özelliği)
  bool isAdmin = false;
  for (int i = 0; i < ADMIN_UIDS_COUNT; ++i) {
    if (cardUID == String(ADMIN_UIDS[i])) { isAdmin = true; break; }
  }
  if (isAdmin) {
    playSuccessSound();
    showIP3s();
    haltRFID();
    delay(800);
    drawInterface();
    return;
  }

  // PC uygulamasına sor: kim bu, giris mi cikis mi, dogum gunu mu (bkz. API.md)
  ScanResult r = sendScan(cardUID, nowTI);

  if (!r.success) {
    Serial.println("[API] Sunucuya ulasilamadi - kayit YOK");
    drawMessage("Sunucuya", "Ulasilamiyor", COLOR_BAD);
    ledBlink(LED_RED_PIN, 3, 120, 120);
    playErrorSound();
    haltRFID();
    delay(800);
    drawInterface();
    return;
  }

  if (r.status == "unauthorized") {
    String asciiName = turkishToAscii(r.name);
    drawMessage("Yetki Yok!", asciiName, COLOR_BAD);
    ledBlink(LED_RED_PIN, 4, 80, 80);
    playErrorSound();
    haltRFID();
    delay(800);
    drawInterface();
    return;
  }

  if (r.status == "ok") {
    String asciiName = turkishToAscii(r.name);

    // PC'nin belirlediği giriş/çıkış durumu
    if (r.action == "giris") {
      drawMessage("Hos geldiniz", asciiName, COLOR_GOOD);
      ledBlink(LED_GREEN_PIN, 2, 120, 100);
    } else {
      drawMessage("Gule gule", asciiName, COLOR_ACCENT);
      ledBlink(LED_GREEN_PIN, 2, 120, 100);
    }
    playCardReadSound();

    if (r.birthday) {
      birthdayCelebrate(asciiName);
    }
  } else {
    // "unknown" veya beklenmeyen bir status
    drawMessage("Kimsin Sen!", " ", COLOR_BAD);
    ledBlink(LED_RED_PIN, 3, 120, 120);
    playErrorSound();
  }

  // Seri porta kayıt özeti
  Serial.println("=== KART OKUNDU ===");
  Serial.println("UID  : " + cardUID);
  Serial.println("Tip  : " + cardType);
  char timebuf[20]; strftime(timebuf, sizeof(timebuf), "%Y-%m-%d %H:%M:%S", &nowTI);
  Serial.println("Saat : " + String(timebuf));
  Serial.println("Durum: " + r.status + (r.name.length() ? " (" + r.name + ")" : ""));
  Serial.println("==================");

  // RFID oturumu kapat
  haltRFID();
  delay(800);   // Çift okuma önleme
  drawInterface();
}
