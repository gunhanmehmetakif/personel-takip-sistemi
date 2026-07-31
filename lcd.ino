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
//    sdcard.h/.cpp     → SD kart okuma/yazma (daimi mount mimarisi)
//    personnel.h/.cpp  → Personel eşleme ve Türkçe→ASCII
//    wifi_helper.h/.cpp→ WiFi bağlantısı, NTP, tarih yardımcıları
//    webserver.h/.cpp  → HTTP sunucu + REST API
// ============================================================

#include <WebServer.h>      // IDE'nin kütüphane yolunu tanıması için burada olmalı

#include "config.h"
#include "globals.h"
#include "display.h"
#include "audio.h"
#include "led.h"
#include "rfid.h"
#include "sdcard.h"
#include "personnel.h"
#include "wifi_helper.h"
#include "web_server.h"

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

  // SPI başlat (bir kez — RC522 ve SD paylaşır, ikisi sürekli açık kalır)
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
  } else {
    showStatus("Wi-Fi HATA - tekrar denenecek", COLOR_BAD);
    playErrorSound();
  }

  // SD kart — bir kez mount et, sürekli açık kalacak
  Serial.println("SD kart mount ediliyor...");
  sdCardAvailable = initSD();
  showStatus(sdCardAvailable ? "SD: yapi hazir" : "SD yok/hatali - kayit yapilamaz",
             sdCardAvailable ? COLOR_GOOD : COLOR_BAD);

  // Web sunucu başlat
  setupWeb();

  // Ana ekranı çiz
  drawInterface();

  Serial.println("=========================");
  Serial.println("Sistem hazir!");
  Serial.println("  Web : http://" + (WiFi.isConnected() ? WiFi.localIP().toString() : String("WiFi yok")));
  Serial.println("  SD  : " + String(sdCardAvailable ? "OK" : "YOK"));
  Serial.println("  NTP : " + String(timeReady ? "OK" : "YOK"));
  Serial.println("=========================");
}

// ============================================================
//  loop()  —  Sürekli çalışır
// ============================================================
void loop() {
  // WiFi / NTP / SD bağlantısını non-blocking sürdür
  maintainConnectivity();

  // Ekranı sadece değiştiğinde güncelle
  checkAndUpdateDisplay();

  // Web isteklerini işle
  handleWebServer();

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

  // Tek SD oturumunda: geçiş sayısı + personel bilgisi + kayıt yazma
  int prevCount = 0;
  Person p; p.ok = false; p.deleted = false;
  bool wrote = false;
  if (sdCardAvailable) {
    prevCount = countUIDToday(cardUID, nowTI);
    p = findPersonByUIDRaw(cardUID);
    if (!p.deleted) wrote = appendAttendanceLine(cardUID, nowTI);
  }

  // İşten çıkarılmış kişi kontrolü
  if (p.ok && p.deleted) {
    String asciiName = turkishToAscii(p.name);
    drawMessage("Yetki Yok!", asciiName, COLOR_BAD);
    ledBlink(LED_RED_PIN, 4, 80, 80);
    playErrorSound();
    sysLog("Yetkisiz kart deneme: " + cardUID + " (" + p.name + ")");
    haltRFID();
    delay(800);
    drawInterface();
    return;
  }

  int todayCount = prevCount + (wrote ? 1 : 0);

  // Admin UID → IP göster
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

  // Personel bilgisi (silinmemiş kişiler için devam eder)
  if (p.ok) {
    String asciiName = turkishToAscii(p.name);

    // Tek → Giriş, Çift → Çıkış
    if (todayCount % 2 == 1) {
      drawMessage("Hos geldiniz", asciiName, COLOR_GOOD);
      ledBlink(LED_GREEN_PIN, 2, 120, 100);
    } else {
      drawMessage("Gule gule", asciiName, COLOR_ACCENT);
      ledBlink(LED_GREEN_PIN, 2, 120, 100);
    }
    playCardReadSound();

    // Doğum günü kontrolü (GG.AA formatı)
    char todayGA[6];
    snprintf(todayGA, sizeof(todayGA), "%02d.%02d", nowTI.tm_mday, nowTI.tm_mon + 1);
    if (p.birth == String(todayGA)) {
      birthdayCelebrate(asciiName);
    }
  } else {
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
  if (p.ok) Serial.println("Kisi : " + p.name + (p.birth.length() ? " (dogum: " + p.birth + ")" : ""));
  else      Serial.println("Kisi : Bilinmeyen");
  Serial.println("Giris#" + String(todayCount) + (todayCount % 2 == 1 ? " [GIRIS]" : " [CIKIS]"));
  Serial.println("Yazildi: " + String(wrote ? "EVET" : "HAYIR (SD yok)"));
  Serial.println("==================");

  // RFID oturumu kapat
  haltRFID();
  delay(800);   // Çift okuma önleme
  drawInterface();
}
