// ============================================================
//  pn532_test.ino  —  v4 donanım doğrulama sketch'i
//  ANA FİRMWARE'İN PARÇASI DEĞİLDİR. Ayrı olarak açılıp yüklenir.
//
//  v4 geçişinde pin haritası ve PN532/LEDC kullanımı bu sketch ile
//  doğrulandı. Kendi AP'sini açar (ESP32_Test / 12345678) ve tarayıcıdan
//  LED + hoparlör + son okunan kart UID'si test edilebilir.
//
//  Ana firmware bu sketch'ten SADECE pin haritasını ve PN532/LEDC
//  kullanımını devraldı; AP + web paneli ana firmware'e taşınmadı
//  (teşhis seri porttan ve LED desenlerinden yapılır).
//
//  DİKKAT: Buradaki UID biçimi ":" ayraçlıdır ve ana firmware ile
//  UYUMSUZDUR. Ana firmware ayraçsız büyük harf ("CE6D7900") kullanır —
//  PC veritabanındaki format budur. Bkz. rfid.cpp / formatUID().
// ============================================================
#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>
#include <Adafruit_PN532.h>

// AP (Access Point) ayarları
const char* ap_ssid = "ESP32_Test";
const char* ap_password = "12345678";

WebServer server(80);

const int KIRMIZI_LED = 33;
const int YESIL_LED = 25;
const int HOPARLOR = 27;

const int PWM_RESOLUSYON = 8;
const int PWM_DUTY = 70;

#define PN532_IRQ   (2)
#define PN532_RESET (3)
Adafruit_PN532 nfc(PN532_IRQ, PN532_RESET);

bool kirmiziDurum = false;
bool yesilDurum = false;

String sonUID = "Henuz kart okunmadi";
unsigned long sonOkumaZamani = 0;

unsigned long baslangicZamani;
unsigned long sonTaramaZamani = 0;
const unsigned long taramaAraligi = 300; // ms

void sayfaGoster() {
  unsigned long calismaSuresi = (millis() - baslangicZamani) / 1000;

  String html = "<!DOCTYPE html><html><head>";
  html += "<meta charset='UTF-8'>";
  html += "<meta name='viewport' content='width=device-width, initial-scale=1'>";
  html += "<title>ESP32 Test Paneli</title>";
  html += "<style>";
  html += "body{font-family:Arial;background:#111;color:#eee;text-align:center;padding:20px;}";
  html += "h1{color:#4CAF50;}";
  html += ".kart{background:#222;border-radius:10px;padding:20px;margin:15px auto;max-width:400px;}";
  html += ".deger{font-size:24px;color:#4CAF50;font-weight:bold;word-break:break-all;}";
  html += ".etiket{font-size:14px;color:#aaa;}";
  html += ".btn{display:inline-block;padding:14px 24px;margin:8px;border-radius:8px;";
  html += "font-size:16px;font-weight:bold;text-decoration:none;color:white;}";
  html += ".btn-kirmizi{background:#e53935;}";
  html += ".btn-kirmizi.kapali{background:#4a1a1a;}";
  html += ".btn-yesil{background:#43a047;}";
  html += ".btn-yesil.kapali{background:#1a3a1a;}";
  html += ".btn-hepsi{background:#555;}";
  html += ".btn-dogru{background:#2e7d32;}";
  html += ".btn-yanlis{background:#c62828;}";
  html += "</style></head><body>";

  html += "<h1>ESP32 Durum Paneli</h1>";

  html += "<div class='kart'>";
  html += "<div class='etiket'>Sistem Durumu</div>";
  html += "<div class='deger' style='font-size:22px;'>CALISIYOR</div>";
  html += "<div class='etiket' style='margin-top:8px;'>Calisma Suresi: " + String(calismaSuresi) + " sn</div>";
  html += "</div>";

  html += "<div class='kart'>";
  html += "<div class='etiket'>PN532 - Son Okunan Kart</div>";
  html += "<div class='deger'>" + sonUID + "</div>";
  html += "</div>";

  html += "<div class='kart'>";
  html += "<div class='etiket'>LED Kontrolu</div><br>";
  html += "<a href='/kirmizi' class='btn btn-kirmizi ";
  html += (kirmiziDurum ? "" : "kapali");
  html += "'>Kirmizi LED (33): " + String(kirmiziDurum ? "ACIK" : "KAPALI") + "</a>";
  html += "<a href='/yesil' class='btn btn-yesil ";
  html += (yesilDurum ? "" : "kapali");
  html += "'>Yesil LED (25): " + String(yesilDurum ? "ACIK" : "KAPALI") + "</a><br>";
  html += "<a href='/hepsikapat' class='btn btn-hepsi'>Hepsini Kapat</a>";
  html += "</div>";

  html += "<div class='kart'>";
  html += "<div class='etiket'>Hoparlor Testi</div><br>";
  html += "<a href='/dogru' class='btn btn-dogru'>Dogru Sesi Cal</a>";
  html += "<a href='/yanlis' class='btn btn-yanlis'>Yanlis Sesi Cal</a>";
  html += "</div>";

  html += "<div class='kart'>";
  html += "<div class='etiket'>Bos Bellek (Heap)</div>";
  html += "<div class='deger' style='font-size:20px;'>" + String(ESP.getFreeHeap() / 1024) + " KB</div>";
  html += "</div>";

  html += "<p style='color:#666;font-size:12px;'>3 saniyede bir otomatik yenilenir</p>";
  html += "<script>setTimeout(function(){location.reload();}, 3000);</script>";

  html += "</body></html>";

  server.send(200, "text/html", html);
}

void kirmiziToggle() {
  kirmiziDurum = !kirmiziDurum;
  digitalWrite(KIRMIZI_LED, kirmiziDurum ? HIGH : LOW);
  server.sendHeader("Location", "/");
  server.send(303);
}

void yesilToggle() {
  yesilDurum = !yesilDurum;
  digitalWrite(YESIL_LED, yesilDurum ? HIGH : LOW);
  server.sendHeader("Location", "/");
  server.send(303);
}

void hepsiniKapat() {
  kirmiziDurum = false;
  yesilDurum = false;
  digitalWrite(KIRMIZI_LED, LOW);
  digitalWrite(YESIL_LED, LOW);
  server.sendHeader("Location", "/");
  server.send(303);
}

void pwmTonCal(int frekans, int sureMs) {
  ledcWriteTone(HOPARLOR, frekans);
  ledcWrite(HOPARLOR, PWM_DUTY);
  delay(sureMs);
  ledcWrite(HOPARLOR, 0);
}

void dogruSesiCal() {
  pwmTonCal(1000, 100);
  delay(20);
  pwmTonCal(1500, 150);
}

void yanlisSesiCal() {
  pwmTonCal(400, 150);
  delay(20);
  pwmTonCal(250, 200);
}

void dogruSesiButon() {
  dogruSesiCal();
  server.sendHeader("Location", "/");
  server.send(303);
}

void yanlisSesiButon() {
  yanlisSesiCal();
  server.sendHeader("Location", "/");
  server.send(303);
}

void kartOkunduTepkisi(String uid) {
  sonUID = uid;
  sonOkumaZamani = millis();

  yesilDurum = true;
  digitalWrite(YESIL_LED, HIGH);
  dogruSesiCal();
}

void setup() {
  Serial.begin(115200);
  baslangicZamani = millis();

  pinMode(KIRMIZI_LED, OUTPUT);
  pinMode(YESIL_LED, OUTPUT);
  digitalWrite(KIRMIZI_LED, LOW);
  digitalWrite(YESIL_LED, LOW);

  ledcAttach(HOPARLOR, 1000, PWM_RESOLUSYON);

  nfc.begin();
  uint32_t versiondata = nfc.getFirmwareVersion();
  if (!versiondata) {
    Serial.println("PN532 bulunamadi!");
  } else {
    Serial.println("PN532 hazir.");
    nfc.SAMConfig();
  }

  Serial.println("Access Point baslatiliyor...");
  WiFi.softAP(ap_ssid, ap_password);

  IPAddress ip = WiFi.softAPIP();
  Serial.print("AP IP adresi: ");
  Serial.println(ip);

  server.on("/", sayfaGoster);
  server.on("/kirmizi", kirmiziToggle);
  server.on("/yesil", yesilToggle);
  server.on("/hepsikapat", hepsiniKapat);
  server.on("/dogru", dogruSesiButon);
  server.on("/yanlis", yanlisSesiButon);
  server.begin();
  Serial.println("Web server basladi.");
}

void loop() {
  server.handleClient();

  if (millis() - sonTaramaZamani > taramaAraligi) {
    sonTaramaZamani = millis();

    uint8_t uid[7];
    uint8_t uidLength;

    bool basarili = nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &uidLength, 100);

    if (basarili) {
      String uidStr = "";
      for (uint8_t i = 0; i < uidLength; i++) {
        if (uid[i] < 0x10) uidStr += "0";
        uidStr += String(uid[i], HEX);
        if (i < uidLength - 1) uidStr += ":";
      }
      uidStr.toUpperCase();

      if (uidStr != sonUID) {
        kartOkunduTepkisi(uidStr);
      }
    }
  }

  if (yesilDurum && (millis() - sonOkumaZamani > 2000)) {
    yesilDurum = false;
    digitalWrite(YESIL_LED, LOW);
  }
}
