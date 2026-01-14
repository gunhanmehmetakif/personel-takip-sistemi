#include <WiFi.h>
#include <WebServer.h>
#include "time.h"
#include <SPI.h>
#include <MFRC522.h>
#include <SD.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>  // I2C LCD ekran kütüphanesi
#include <esp_task_wdt.h>       // Watchdog timer için

// 📌 Wi-Fi Bilgileri
// UYARI: Gerçek WiFi bilgilerinizi buraya girin
const char* ssid = "YOUR_WIFI_SSID";
const char* password = "YOUR_WIFI_PASSWORD";

// 📌 NTP Sunucu Ayarları
const char* ntpServer = "pool.ntp.org";
const long  gmtOffset_sec = 10800;  // Türkiye UTC+3
const int   daylightOffset_sec = 0;

// 📌 ESP32 Pin Tanımlamaları
#define SS_PIN  5
#define RST_PIN 15
#define SD_CS   4  // SD kart modülü için CS pini
#define RED_LED_PIN 25
#define GREEN_LED_PIN 26
#define BUZZER_PIN 27

MFRC522 rfid(SS_PIN, RST_PIN);
WebServer server(80);

// 📌 LCD Ekran Tanımlamaları
LiquidCrystal_I2C lcd(0x27, 16, 2); // LCD adresi (0x27), 16 sütun, 2 satır

// Last displayed time and date
String lastTime = "";
String lastDate = "";

// Sistem durumu kontrol değişkenleri
unsigned long lastNTPSync = 0;
const unsigned long NTP_SYNC_INTERVAL = 3600000; // 1 saat
bool systemHealthy = true;
unsigned long lastCardRead = 0;
const unsigned long CARD_READ_TIMEOUT = 1000; // Kart okuma zaman aşımı
unsigned long lastRFIDReset = 0;
const unsigned long RFID_RESET_INTERVAL = 300000; // 5 dakikada bir reset
int consecutiveReadFailures = 0;
const int MAX_READ_FAILURES = 50; // Arka arkaya 50 başarısız okuma

// 📌 Dosya ve Klasör Oluşturma
void createDefaultFile() {
  // Eğer dosya yoksa, "Personeller.txt" dosyasını oluştur
  if (!SD.exists("/Personeller.txt")) {
    Serial.println("Personeller.txt bulunamadı, oluşturuluyor...");
    File file = SD.open("/Personeller.txt", FILE_WRITE);
    if (file) {
      file.println("ID,Ad Soyad,Dogum Tarihi"); // Örnek başlık satırı
      file.close();
      Serial.println("Personeller.txt oluşturuldu.");
    } else {
      Serial.println("Personeller.txt oluşturulamadı!");
      lcd.clear();
      lcd.print("Dosya olusturulamadi!");
      digitalWrite(RED_LED_PIN, HIGH);
      playErrorTone();  // Hata sesi çalacak
    }
  } else {
    Serial.println("Personeller.txt bulundu.");
  }
}

// 📌 Kart ID'sini Dosyada Kontrol Et ve Bilgileri Al
String getCardInfo(const String& cardID) {
  File file = SD.open("/Personeller.txt", FILE_READ);
  if (!file) {
    Serial.println("Personeller.txt okunamadı!");
    lcd.clear();
    lcd.print("Dosya okunamadi!");
    digitalWrite(RED_LED_PIN, HIGH);
    playErrorTone();  // Hata sesi çalacak
    return "";
  }

  while (file.available()) {
    String line = file.readStringUntil('\n');
    int commaIndex = line.indexOf(',');
    if (commaIndex != -1) {
      String id = line.substring(0, commaIndex);
      if (id == cardID) {
        file.close();
        return line.substring(commaIndex + 1); // Kart ID'si bulundu, bilgileri döndür
      }
    }
  }

  file.close();
  return ""; // Kart ID'si bulunamadı
}

// 📌 Türkçe Karakter Dönüştürme Fonksiyonu
String convertTurkishChars(String str) {
  str.replace("ç", "c");
  str.replace("Ç", "C");
  str.replace("ğ", "g");
  str.replace("Ğ", "G");
  str.replace("ı", "i");
  str.replace("İ", "I");
  str.replace("ö", "o");
  str.replace("Ö", "O");
  str.replace("ş", "s");
  str.replace("Ş", "S");
  str.replace("ü", "u");
  str.replace("Ü", "U");
  return str;
}

// 📌 WiFi Bağlantısını Kontrol Et ve Yeniden Bağlan
void checkWiFiConnection() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi bağlantısı kesildi, yeniden bağlanılıyor...");
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("WiFi Baglaniyor");
    
    WiFi.disconnect();
    WiFi.begin(ssid, password);
    
    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 20) {
      delay(500);
      Serial.print(".");
      attempts++;
    }
    
    if (WiFi.status() == WL_CONNECTED) {
      Serial.println("\nWiFi yeniden bağlandı!");
      systemHealthy = true;
    } else {
      Serial.println("\nWiFi bağlantısı başarısız!");
      systemHealthy = false;
      digitalWrite(RED_LED_PIN, HIGH);
      playErrorTone();
    }
  }
}

// 📌 NTP Zaman Senkronizasyonu
void syncNTPTime() {
  if (millis() - lastNTPSync > NTP_SYNC_INTERVAL) {
    Serial.println("NTP zaman senkronizasyonu yapılıyor...");
    configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
    
    // Zaman alınana kadar bekle (maksimum 10 saniye)
    int attempts = 0;
    struct tm timeinfo;
    while (!getLocalTime(&timeinfo) && attempts < 20) {
      delay(500);
      attempts++;
    }
    
    if (attempts < 20) {
      lastNTPSync = millis();
      Serial.println("NTP senkronizasyonu başarılı!");
    } else {
      Serial.println("NTP senkronizasyonu başarısız!");
      systemHealthy = false;
    }
  }
}

// 📌 RFID Modül Tam Reset Fonksiyonu
void resetRFIDModule() {
  Serial.println("RFID modülü reset ediliyor...");
  
  // Modülü tamamen kapat
  rfid.PCD_Reset();
  delay(100);
  
  // SPI bağlantısını yeniden başlat
  SPI.end();
  delay(50);
  SPI.begin();
  
  // RFID modülünü yeniden başlat
  rfid.PCD_Init();
  delay(100);
  
  // Self test yap
  byte version = rfid.PCD_ReadRegister(rfid.VersionReg);
  if (version == 0x00 || version == 0xFF) {
    Serial.println("RFID modül hatası tespit edildi!");
    systemHealthy = false;
    digitalWrite(RED_LED_PIN, HIGH);
    playErrorTone();
  } else {
    Serial.println("RFID modül başarıyla reset edildi.");
    systemHealthy = true;
    digitalWrite(RED_LED_PIN, LOW);
  }
  
  lastRFIDReset = millis();
  consecutiveReadFailures = 0;
}

// 📌 Periyodik RFID Kontrol ve Reset
void checkRFIDHealth() {
  // 5 dakikada bir otomatik reset
  if (millis() - lastRFIDReset > RFID_RESET_INTERVAL) {
    resetRFIDModule();
  }
  
  // Çok fazla başarısız okuma varsa acil reset
  if (consecutiveReadFailures > MAX_READ_FAILURES) {
    Serial.println("Çok fazla başarısız okuma, acil reset yapılıyor...");
    resetRFIDModule();
  }
}

// 📌 HTTP Sunucu Endpoint'leri
void handleUpload() {
  // CORS header'ları ekle
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "Content-Type");
  
  // Erişim loglama (güvenlik için)
  IPAddress clientIP = server.client().remoteIP();
  Serial.println("Upload isteği: " + clientIP.toString());
  
  if (server.method() == HTTP_POST) {
    String content = server.arg(0);
    
    // Dosya boyutu kontrolü (maksimum 10KB)
    if (content.length() > 10240) {
      server.send(413, "text/plain", "Dosya çok büyük.");
      playErrorTone();
      return;
    }
    
    // Zararlı karakterleri kontrol et
    if (content.indexOf("<script") != -1 || content.indexOf("<?php") != -1) {
      server.send(400, "text/plain", "Geçersiz dosya içeriği.");
      playErrorTone();
      return;
    }
    
    File file = SD.open("/Personeller.txt", FILE_WRITE);
    if (!file) {
      server.send(500, "text/plain", "SD kart yazma hatası.");
      playErrorTone();
      return;
    }
    file.print(content);
    file.close();
    server.send(200, "text/plain", "Dosya başarıyla yüklendi.");
    Serial.println("Yeni Personeller dosyası yüklendi.");
  } else {
    server.send(405, "text/plain", "Sadece POST destekleniyor.");
  }
}

void handleDosyaListesi() {
  // CORS header'ları ekle
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "Content-Type");
  
  if (!SD.begin(SD_CS)) {
    server.send(500, "text/plain", "SD kart başlatılamadı!");
    playErrorTone();  // Hata sesi çalacak
    return;
  }

  File dir = SD.open("/kayitlar");
  if (!dir || !dir.isDirectory()) {
    server.send(500, "text/plain", "Klasör bulunamadı!");
    playErrorTone();  // Hata sesi çalacak
    return;
  }

  String json = "[";
  File file = dir.openNextFile();
  bool firstItem = true;
  while (file) {
    if (!file.isDirectory() && String(file.name()).endsWith(".txt")) {
      if (!firstItem) json += ",";
      json += "\"" + String(file.name()) + "\"";
      firstItem = false;
    }
    file = dir.openNextFile();
  }
  json += "]";

  server.send(200, "application/json", json);
}

// 📌 /dosya_icerik?dosya=YYYY-MM-DD.txt → Belirtilen dosyanın içeriğini döndürür
void handleDosyaIcerik() {
  // CORS header'ları ekle
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "Content-Type");
  
  if (!server.hasArg("dosya")) {
    server.send(400, "text/plain", "Dosya parametresi eksik!");
    playErrorTone();  // Hata sesi çalacak
    return;
  }

  String dosyaAdi = "/kayitlar/" + server.arg("dosya");
  if (!SD.exists(dosyaAdi)) {
    server.send(404, "text/plain", "Dosya bulunamadı!");
    playErrorTone();  // Hata sesi çalacak
    return;
  }

  File file = SD.open(dosyaAdi, FILE_READ);
  if (!file) {
    server.send(500, "text/plain", "Dosya açılamadı!");
    playErrorTone();  // Hata sesi çalacak
    return;
  }

  server.sendHeader("Content-Type", "text/plain");
  server.sendHeader("Connection", "close");

  String response = "";
  while (file.available()) {
    response += (char)file.read();
  }
  file.close();

  server.send(200, "text/plain", response);
}

// 📌 CORS Preflight İstekleri İçin OPTIONS Handler
void handleOptions() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "Content-Type");
  server.send(200, "text/plain", "");
}

// 📌 Personeller.txt dosyasının içeriğini döndüren endpoint
void handlePersoneller() {
  // CORS header'ları ekle
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "Content-Type");
  
  if (!SD.exists("/Personeller.txt")) {
    server.send(404, "text/plain", "Personeller.txt dosyası bulunamadı!");
    return;
  }

  File file = SD.open("/Personeller.txt", FILE_READ);
  if (!file) {
    server.send(500, "text/plain", "Personeller.txt dosyası açılamadı!");
    playErrorTone();
    return;
  }

  server.sendHeader("Content-Type", "text/plain; charset=utf-8");
  server.sendHeader("Connection", "close");

  String response = "";
  while (file.available()) {
    response += (char)file.read();
  }
  file.close();

  server.send(200, "text/plain", response);
}

// 📌 Buzzer ile Ses Üretim Fonksiyonu (Aktif Buzzer)
void playTone(int frequency, int duration) {
    digitalWrite(BUZZER_PIN, HIGH);
    delay(duration);
    digitalWrite(BUZZER_PIN, LOW);
}

// 📌 Hata Sesi Üretim Fonksiyonu
void playErrorTone() {
    // 2 kısa bip ardından 1 uzun bip
    playTone(1000, 100);
    delay(100);
    playTone(1000, 100);
    delay(100);
    playTone(1000, 300);
}

// 📌 Doğru Kart Sesi Üretim Fonksiyonu
void playSuccessTone() {
    // Tek kısa bip
    playTone(1000, 100);
}

// 📌 Doğum Günü Kutlama Sesi Üretim Fonksiyonu
void playBirthdayCelebrationTone() {
    for (int i = 0; i < 6; i++) {  // 6 farklı ton çalalım
        playTone(3000, 150);  // Yüksek frekanslı kısa ton
        delay(150);
        playTone(2500, 150);  // Farklı bir ton daha
        delay(150);
    }
}

// 📌 Patlama Sesi Üretim Fonksiyonu
void playExplosionSound() {
    for (int i = 1000; i < 5000; i += 500) {
        playTone(i, 50);  
    }
    for (int i = 5000; i > 1000; i -= 500) {
        playTone(i, 50);  
    }
}

// 📌 Geri Sayım Fonksiyonu
void countdownOnLCD(int seconds) {
    for (int i = seconds; i >= 0; i--) {
        esp_task_wdt_reset(); // Watchdog reset
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print(i);
        digitalWrite(GREEN_LED_PIN, HIGH);
        digitalWrite(RED_LED_PIN, LOW);
        playTone(2000, 100);
        delay(200);
        digitalWrite(GREEN_LED_PIN, LOW);
        digitalWrite(RED_LED_PIN, HIGH);
        playTone(2500, 100);
        delay(200);
    }

    // Patlama efekti
    for (int i = 0; i < 10; i++) { 
        esp_task_wdt_reset(); // Watchdog reset
        digitalWrite(GREEN_LED_PIN, HIGH);
        digitalWrite(RED_LED_PIN, HIGH);
        playTone(random(1000, 5000), 100);  // Rastgele frekansta ses çıkar
        delay(100);
        digitalWrite(GREEN_LED_PIN, LOW);
        digitalWrite(RED_LED_PIN, LOW);
        delay(100);
    }

    // Uzun bip sesi - kısaltalım
    esp_task_wdt_reset(); // Watchdog reset
    playTone(1000, 1000); // 3 saniye yerine 1 saniye

    // "Doğum Günün Kutlu Olsun" Mesajı ve bip sesleri
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Dogum gunun");
    lcd.setCursor(0, 1);
    lcd.print("kutlu olsun!");
    for (int i = 0; i < 6; i++) {
        playTone(1000, 100);
        delay(100);
    }
    esp_task_wdt_reset(); // Watchdog reset
    delay(2000); // 3 saniye yerine 2 saniye
}

// 📌 Doğum Günü Geri Sayım ve Efektler Fonksiyonu
void birthdayCountdown() {
    esp_task_wdt_reset(); // Watchdog reset
    delay(1000); // 2 saniye yerine 1 saniye
    countdownOnLCD(5);
}

void setup() {
  Serial.begin(115200);
  
  // 📌 Watchdog Timer Başlat (60 saniye - daha uzun süre)
  esp_task_wdt_deinit(); // Önce mevcut watchdog'u temizle
  esp_task_wdt_config_t wdt_config = {
    .timeout_ms = 60000, // 60 saniye timeout (daha uzun)
    .idle_core_mask = (1 << portNUM_PROCESSORS) - 1,
    .trigger_panic = true
  };
  esp_task_wdt_init(&wdt_config);
  esp_task_wdt_add(NULL);
  
  SPI.begin();

  // 📌 LED ve Buzzer Pinlerini Ayarla
  pinMode(RED_LED_PIN, OUTPUT);
  pinMode(GREEN_LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  rfid.PCD_Init();
  Serial.println("✅ RC522 Hazır");
  
  // RFID reset zamanını başlat
  lastRFIDReset = millis();

  // 📌 LCD Ekranı Başlat
  lcd.begin(16, 2);
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("Sistem");
  lcd.setCursor(0, 1);
  lcd.print("Baslatiliyor");

  // 📌 Wi-Fi Bağlantısı
  WiFi.begin(ssid, password);
  Serial.print("🔗 Wi-Fi'ye bağlanıyor");
  
  int wifiAttempts = 0;
  while (WiFi.status() != WL_CONNECTED && wifiAttempts < 40) { // Maksimum 20 saniye
    delay(500);
    Serial.print(".");
    playTone(1000, 100);
    digitalWrite(GREEN_LED_PIN, HIGH);
    delay(100);
    digitalWrite(GREEN_LED_PIN, LOW);
    wifiAttempts++;
    
    // Her 10 denemede bir watchdog reset
    if (wifiAttempts % 10 == 0) {
      esp_task_wdt_reset();
    }
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\n✅ Wi-Fi Bağlandı!");
  } else {
    Serial.println("\n⚠ Wi-Fi bağlantısı başarısız!");
  }

  // 📌 NTP Zamanını Ayarla
  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);

  // 📌 SD Kartı Başlat
  if (!SD.begin(SD_CS)) {
    Serial.println("⚠ SD Kart başlatılamadı!");
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("SD Kart Hatasi!");
    digitalWrite(RED_LED_PIN, HIGH);
    playErrorTone();  // Hata sesi çalacak
    while (1);
  }
  Serial.println("✅ SD Kart Başarıyla Başlatıldı!");
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("SD Kart Baslatildi");

  // 📌 "kayitlar" klasörünü oluştur
  if (!SD.exists("/kayitlar")) {
    if (SD.mkdir("/kayitlar")) {
      Serial.println("✅ 'kayitlar' klasörü oluşturuldu!");
    } else {
      Serial.println("⚠ 'kayitlar' klasörü oluşturulamadı!");
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Klasor olusturulamadi!");
      digitalWrite(RED_LED_PIN, HIGH);
      playErrorTone();  // Hata sesi çalacak
    }
  }

  // 📌 "Personeller.txt" dosyasını kontrol et ve oluştur
  createDefaultFile();

  // 📌 HTTP Sunucu Endpoint'leri
  server.on("/upload", HTTP_POST, handleUpload);
  server.on("/dosya_listesi", HTTP_GET, handleDosyaListesi);
  server.on("/dosya_icerik", HTTP_GET, handleDosyaIcerik);
  server.on("/personeller", HTTP_GET, handlePersoneller);
  // CORS preflight istekleri için
  server.on("/upload", HTTP_OPTIONS, handleOptions);
  server.on("/dosya_listesi", HTTP_OPTIONS, handleOptions);
  server.on("/dosya_icerik", HTTP_OPTIONS, handleOptions);
  server.on("/personeller", HTTP_OPTIONS, handleOptions);
  server.begin();
  Serial.println("✅ HTTP Sunucu Başlatıldı!");

  // 📌 Başarılı Başlatma Mesajı
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Sistem ");
  lcd.setCursor(0, 1);
  lcd.print("Baslatildi");
  digitalWrite(GREEN_LED_PIN, HIGH);
  playTone(1500, 500);
  esp_task_wdt_reset(); // Watchdog reset
  delay(1000); // 2 saniye yerine 1 saniye

  // 📌 Ana Ekranı Göster
  lcd.clear();
  lcd.setCursor(0, 1);
  lcd.print("Kart Okutun");
  digitalWrite(GREEN_LED_PIN, LOW);
}

void updateTimeAndDate() {
  struct tm timeinfo;
  if (getLocalTime(&timeinfo)) {
    char timeStr[6];
    char dateStr[6];
    sprintf(timeStr, "%02d:%02d", timeinfo.tm_hour, timeinfo.tm_min);
    sprintf(dateStr, "%02d.%02d", timeinfo.tm_mday, timeinfo.tm_mon + 1);

    String timeString = String(timeStr);
    String dateString = String(dateStr);

    if (timeString != lastTime || dateString != lastDate) {
      lastTime = timeString;
      lastDate = dateString;

      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print(timeString);
      lcd.setCursor(11, 0);
      lcd.print(dateString);
      lcd.setCursor(0, 1);
      lcd.print("Kart Okutun");
    }
  }
}

void loop() {
  // 📌 Watchdog Timer Reset
  esp_task_wdt_reset();
  
  // 📌 Sistem Sağlığı Kontrolleri
  checkWiFiConnection();
  syncNTPTime();
  checkRFIDHealth();
  
  server.handleClient();

  // 📌 Ana Ekranı Güncelle
  updateTimeAndDate();

  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial()) {
    consecutiveReadFailures++;
    
    // Kart okuma zaman aşımı kontrolü
    if (millis() - lastCardRead > CARD_READ_TIMEOUT) {
      lastCardRead = millis();
      
      // Her 10 başarısız denemede bir hafif reset
      if (consecutiveReadFailures % 10 == 0) {
        Serial.println("RFID okuma sorunu, hafif reset yapılıyor...");
        rfid.PCD_Reset();
        rfid.PCD_Init();
        delay(50);
      }
    }
    return;
  }

  // Başarılı okuma
  consecutiveReadFailures = 0;
  lastCardRead = millis();

  // 📌 Kart UID Bilgisini Al (Büyük Harf ile Formatla)
  String uidStr = "";
  for (byte i = 0; i < rfid.uid.size; i++) {
    char hexStr[3];  
    sprintf(hexStr, "%02X", rfid.uid.uidByte[i]);  // HEX büyük harf
    uidStr += hexStr;
  }

  // 📌 Zaman Bilgisini Al
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    Serial.println("⚠ Zaman bilgisi alınamadı!");
    playErrorTone();  // Hata sesi çalacak
    return;
  }

  // 📌 Dosya Adını Oluştur (örn: /kayitlar/2025-02-08.txt)
  char fileName[30];
  sprintf(fileName, "/kayitlar/%04d-%02d-%02d.txt", timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday);

  // 📌 Zaman Formatını Oluştur (örn: 2025-01-23 20:40:31)
  char dateTimeStr[25];
  sprintf(dateTimeStr, "%04d-%02d-%02d %02d:%02d:%02d", 
          timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday,
          timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);

  // 📌 Kart Bilgilerini Dosyaya Yaz
  File logFile = SD.open(fileName, FILE_APPEND);
  if (logFile) {
    logFile.print(uidStr);
    logFile.print(",");
    logFile.println(dateTimeStr);
    logFile.flush(); // Verinin fiziksel olarak yazılmasını garanti et
    logFile.close();
    
    Serial.print("✅ Kayıt eklendi: ");
    Serial.print(uidStr);
    Serial.print(",");
    Serial.println(dateTimeStr);

    // 📌 Gün İçindeki Kart Okutma Sayısını Getir
    char dateStr[11];
    sprintf(dateStr, "%04d-%02d-%02d", timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday);
    int scanCount = getCardScanCount(uidStr, dateStr);

    // 📌 Belirli Kart ID'leri İçin Sunucu Adresini Göster
    // NOT: Kendi admin kart ID'lerinizi buraya ekleyin
    if (uidStr == "ADMIN_CARD_1" || uidStr == "ADMIN_CARD_2") {
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print(WiFi.localIP().toString());
      esp_task_wdt_reset(); // Watchdog reset
      delay(3000); // 5 saniye yerine 3 saniye
      lcd.clear();
      lcd.setCursor(0, 1);
      lcd.print("Kart Okutun");
    } else {
      // 📌 Personel Bilgilerini Getir
      String cardInfo = getCardInfo(uidStr);
      if (cardInfo != "") {
        int commaIndex = cardInfo.indexOf(',');
        String name = cardInfo.substring(0, commaIndex);
        String birthDate = cardInfo.substring(commaIndex + 1);

        // 📌 Doğum Günü Kontrolü
        char birthDateStr[6];
        sprintf(birthDateStr, "%02d.%02d", timeinfo.tm_mday, timeinfo.tm_mon + 1);
        bool isBirthday = (birthDate == birthDateStr);

        // 📌 Hoş Geldiniz veya Güle Güle Mesajı Göster
        lcd.clear();
        lcd.setCursor(0, 0);
        if (scanCount % 2 == 1) {
          lcd.print("Hos geldiniz");
        } else {
          lcd.print("Gule gule");
        }
        lcd.setCursor(0, 1);
        lcd.print(convertTurkishChars(name));
        digitalWrite(GREEN_LED_PIN, HIGH);
        playSuccessTone();  // Doğru kart sesi
        esp_task_wdt_reset(); // Watchdog reset
        delay(1500); // 2 saniye yerine 1.5 saniye
        digitalWrite(GREEN_LED_PIN, LOW);

        if (isBirthday) {
          birthdayCountdown();  // Doğum günü geri sayımı ve efektleri
        }
      } else {
        // 📌 Kart Bilinmiyor
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("Kimsin Sen!");
        digitalWrite(RED_LED_PIN, HIGH);
        playErrorTone();
        esp_task_wdt_reset(); // Watchdog reset
        delay(1500); // 2 saniye yerine 1.5 saniye
        digitalWrite(RED_LED_PIN, LOW);
      }
    }
  } else {
    Serial.println("⚠ Kayıt dosyasına yazılamadı!");
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Dosya yazma hatasi!");
    digitalWrite(RED_LED_PIN, HIGH);
    playErrorTone();
    esp_task_wdt_reset(); // Watchdog reset
    delay(1500); // 2 saniye yerine 1.5 saniye
    digitalWrite(RED_LED_PIN, LOW);
  }

  // 📌 Kartı Devreden Çıkar
  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
}

int getCardScanCount(const String& cardID, const String& date) {
  String fileName = "/kayitlar/" + date + ".txt";
  if (!SD.exists(fileName)) {
    return 0;
  }

  File file = SD.open(fileName, FILE_READ);
  if (!file) {
    Serial.println("Kayıt dosyası okunamadı!");
    playErrorTone();  // Hata sesi çalacak
    return 0;
  }

  int count = 0;
  while (file.available()) {
    String line = file.readStringUntil('\n');
    if (line.indexOf(cardID) != -1) {
      count++;
    }
  }

  file.close();
  return count;
}