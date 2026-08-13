// ============================================================
//  portal.cpp  —  İlk Kurulum Portali Implementasyonu
//
//  Kullanılan kütüphanelerin ÜÇÜ DE ESP32 core ile birlikte gelir;
//  ek kurulum gerekmez: WebServer, DNSServer, WiFi.
//
//  TASARIM NOTU — neden "kaydet, yeniden başlat, dene" ve kayıt anında
//  test YOK: kurulum sırasında telefon cihazın AP'sine bağlıdır. ESP32
//  aynı anda bir ev ağına bağlanmayı denerse (AP_STA) softAP kanalı
//  hedef ağın kanalına ZORLA kaydırılır ve telefonun portal bağlantısı
//  o anda kopar — kullanıcı sonucu göremez. Bu yüzden bilgiler kaydedilir,
//  cihaz yeniden başlar ve bağlantıyı temiz bir STA modunda dener.
//  Bağlantı kurulamazsa (yanlış şifre) cihaz portale kendiliğinden geri
//  döner; bkz. settings.h → verified bayrağı.
//
//  Ağ taraması bunun istisnasıdır: tarama kanal atlar ama hiçbir ağa
//  BAĞLANMAZ, softAP kanalı sabit kalır. Tarama boyunca portal
//  bağlantısı kısa süre yavaşlar, kopmaz.
// ============================================================
#include "portal.h"
#include "portal_page.h"
#include "settings.h"
#include "globals.h"
#include "status.h"
#include "led.h"
#include "audio.h"

#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ArduinoJson.h>
#include <esp_system.h>

// ---- Portal durumu ----
static WebServer      s_web(80);
static DNSServer      s_dns;
static const IPAddress AP_IP(192, 168, 4, 1);
static unsigned long  s_yenidenBaslatAn = 0;   // 0 = planlanmadı

// WiFi.scanComplete() dönüş kodları. Çekirdekte WIFI_SCAN_RUNNING /
// WIFI_SCAN_FAILED makroları var ama sürümler arası yeri değiştiği için
// değerler burada açıkça yazıldı.
static const int TARAMA_SURUYOR   = -1;
static const int TARAMA_BASLAMADI = -2;   // hiç başlatılmadı veya başarısız

// ============================================================
//  apAdi()  —  "PTS-Kurulum-A3F1"  (MAC'in son 2 baytı)
//  Aynı ortamda birden fazla cihaz kurulurken hangisinin hangisi
//  olduğu ayırt edilebilsin diye MAC eki var.
// ============================================================
static String apAdi() {
  uint8_t mac[6];
  WiFi.macAddress(mac);
  char ek[8];
  snprintf(ek, sizeof(ek), "%02X%02X", mac[4], mac[5]);
  return String(SETUP_AP_SSID_PREFIX) + "-" + ek;
}

// ============================================================
//  jsonGonder() / sayfaGonder() / yonlendir()
// ============================================================
static void jsonGonder(const String &govde) {
  s_web.send(200, "application/json", govde);
}

static void sayfaGonder() {
  // send_P: sayfa flash'tan doğrudan akıtılır, RAM'e kopyalanmaz.
  s_web.sendHeader("Cache-Control", "no-store");
  s_web.send_P(200, "text/html", PORTAL_HTML);
}

// İşletim sisteminin "internet var mı" yoklamasına verilen cevap.
// 302 + Location => "burada captive portal var" demektir; OS tarayıcıyı açar.
static void yonlendir() {
  s_web.sendHeader("Location", "http://" + AP_IP.toString() + "/", true);
  s_web.send(302, "text/plain", "");
}

// ============================================================
//  handleAgler()  —  GET /api/agler
//  Tarama ASENKRON yapılır: portal isteği bloklamaz, tarayıcı
//  "tarama" cevabı aldıkça yeniden sorar.
// ============================================================
static void handleAgler() {
  const int n = WiFi.scanComplete();

  if (n == TARAMA_BASLAMADI) {
    WiFi.scanNetworks(true /* asenkron */, false /* gizli ağlar hariç */);
    jsonGonder("{\"durum\":\"tarama\"}");
    return;
  }
  if (n == TARAMA_SURUYOR) {
    jsonGonder("{\"durum\":\"tarama\"}");
    return;
  }

  // ---- Sonuçlar hazır: aynı SSID'nin en güçlü kaydını tut, güce göre sırala ----
  struct AgKaydi { String ad; int32_t guc; bool sifreli; };
  static const int AZAMI = 20;
  AgKaydi liste[AZAMI];
  int sayi = 0;

  for (int i = 0; i < n; i++) {
    const String ad = WiFi.SSID(i);
    if (ad.isEmpty()) continue;             // gizli ağ — listede işe yaramaz

    const int32_t guc     = WiFi.RSSI(i);
    const bool    sifreli = (WiFi.encryptionType(i) != WIFI_AUTH_OPEN);

    // Aynı SSID birden çok kanaldan/mesh noktasından görünebilir
    int mevcut = -1;
    for (int j = 0; j < sayi; j++) {
      if (liste[j].ad == ad) { mevcut = j; break; }
    }
    if (mevcut >= 0) {
      if (guc > liste[mevcut].guc) liste[mevcut].guc = guc;
      continue;
    }
    if (sayi < AZAMI) liste[sayi++] = {ad, guc, sifreli};
  }
  WiFi.scanDelete();   // sonuç tamponunu bırak — yoksa RAM'de kalır

  // Sinyal gücüne göre azalan sıralama (ekleme sıralaması; liste küçük)
  for (int i = 1; i < sayi; i++) {
    AgKaydi k = liste[i];
    int j = i - 1;
    while (j >= 0 && liste[j].guc < k.guc) { liste[j + 1] = liste[j]; j--; }
    liste[j + 1] = k;
  }

  JsonDocument doc;
  doc["durum"] = "tamam";
  JsonArray arr = doc["aglar"].to<JsonArray>();
  for (int i = 0; i < sayi; i++) {
    JsonObject o  = arr.add<JsonObject>();
    o["ad"]       = liste[i].ad;
    o["guc"]      = liste[i].guc;
    o["sifreli"]  = liste[i].sifreli;
  }

  String out;
  serializeJson(doc, out);
  Serial.printf("[PORTAL] Tarama bitti — %d ag listelendi\n", sayi);
  jsonGonder(out);
}

// ============================================================
//  adresiDuzelt()  —  Kullanıcının yazdığı sunucu adresini normalleştir
//    "192.168.1.6:3100"        -> "http://192.168.1.6:3100"
//    "http://192.168.1.6:3100/"-> "http://192.168.1.6:3100"
//  Sondaki "/" mutlaka atılır: api_client.cpp yolu ("/api/v1/scan")
//  doğrudan ekliyor, çift "//" bazı sunucularda 404 üretir.
// ============================================================
static String adresiDuzelt(String url) {
  url.trim();
  if (!url.startsWith("http://") && !url.startsWith("https://")) {
    url = "http://" + url;
  }
  while (url.endsWith("/")) url.remove(url.length() - 1);
  return url;
}

// ============================================================
//  handleKaydet()  —  POST /api/kaydet
// ============================================================
static void handleKaydet() {
  String ssid    = s_web.arg("ssid");
  String sifre   = s_web.arg("sifre");
  String sunucu  = s_web.arg("sunucu");
  String anahtar = s_web.arg("anahtar");

  ssid.trim();
  anahtar.trim();
  sunucu = adresiDuzelt(sunucu);

  const char* hata = nullptr;
  if (ssid.isEmpty())                      hata = "Ag adi (SSID) bos olamaz.";
  else if (ssid.length() > 32)             hata = "Ag adi en fazla 32 karakter olabilir.";
  else if (sifre.length() > 63)            hata = "Wi-Fi sifresi en fazla 63 karakter olabilir.";
  else if (sunucu.length() < 12)           hata = "Sunucu adresi gecersiz. Ornek: http://192.168.1.50:3100";
  else if (anahtar.isEmpty())              hata = "API anahtari bos olamaz.";

  if (hata) {
    JsonDocument d;
    d["ok"]   = false;
    d["hata"] = hata;
    String out;
    serializeJson(d, out);
    Serial.printf("[PORTAL] Kayit reddedildi: %s\n", hata);
    jsonGonder(out);
    return;
  }

  if (!settingsSave(ssid, sifre, sunucu, anahtar)) {
    jsonGonder("{\"ok\":false,\"hata\":\"Ayarlar kaydedilemedi (NVS hatasi).\"}");
    return;
  }

  jsonGonder("{\"ok\":true}");
  playDogruSesi();

  // Cevabın tarayıcıya ULAŞMASI için hemen restart edilmez; portal
  // döngüsü bu damgayı görüp kısa bir süre sonra yeniden başlatır.
  s_yenidenBaslatAn = millis();
  Serial.println("[PORTAL] Ayarlar kaydedildi — cihaz yeniden baslatiliyor");
}

// ============================================================
//  uclariKur()  —  HTTP uçları + captive portal yoklama adresleri
// ============================================================
static void uclariKur() {
  s_web.on("/",            HTTP_GET,  sayfaGonder);
  s_web.on("/api/agler",   HTTP_GET,  handleAgler);
  s_web.on("/api/kaydet",  HTTP_POST, handleKaydet);

  // iOS / macOS: yoklama sayfasının içeriği "Success" DEĞİLSE portal
  // penceresi açılır. Bu yüzden yönlendirme değil, sayfanın kendisi verilir.
  s_web.on("/hotspot-detect.html",        HTTP_GET, sayfaGonder);
  s_web.on("/library/test/success.html",  HTTP_GET, sayfaGonder);

  // Android (/generate_204 → normalde 204 bekler) ve Windows (NCSI)
  s_web.on("/generate_204", HTTP_GET, yonlendir);
  s_web.on("/gen_204",      HTTP_GET, yonlendir);
  s_web.on("/connecttest.txt", HTTP_GET, yonlendir);
  s_web.on("/ncsi.txt",        HTTP_GET, yonlendir);
  s_web.on("/redirect",        HTTP_GET, yonlendir);
  s_web.on("/canonical.html",  HTTP_GET, yonlendir);
  s_web.on("/success.txt",     HTTP_GET, yonlendir);

  // Tarayıcı sekmesinde simge arar; 404 log kalabalığı yapmasın
  s_web.on("/favicon.ico", HTTP_GET, []() { s_web.send(204, "text/plain", ""); });

  // Geri kalan HER adres kurulum sayfasına yönlendirilir — DNS zaten
  // bütün alan adlarını buraya çevirdiği için "neredeyse her site"
  // bu satıra düşer.
  s_web.onNotFound(yonlendir);
}

// ============================================================
//  portalBaslat()  —  GERİ DÖNMEZ
// ============================================================
void portalBaslat(const char* sebep) {
  const String ad = apAdi();
  const bool   sifreli = (strlen(SETUP_AP_PASSWORD) >= 8);

  Serial.println("\n=== KURULUM MODU ===");
  Serial.printf("Sebep: %s\n", sebep);

  WiFi.persistent(false);
  WiFi.mode(WIFI_AP_STA);          // AP: portal, STA: ağ taraması için
  WiFi.setSleep(false);
  WiFi.softAPConfig(AP_IP, AP_IP, IPAddress(255, 255, 255, 0));
  // kanal 1, gizli değil, en fazla 4 istemci
  WiFi.softAP(ad.c_str(), sifreli ? SETUP_AP_PASSWORD : nullptr, 1, 0, 4);

  // Bütün alan adlarını cihazın kendi IP'sine çevir — captive portal'ın kalbi
  s_dns.setErrorReplyCode(DNSReplyCode::NoError);
  s_dns.start(53, "*", AP_IP);

  uclariKur();
  s_web.begin();

  Serial.println("--------------------------------");
  Serial.println("  Wi-Fi agi : " + ad);
  Serial.println("  Sifre     : " + String(sifreli ? SETUP_AP_PASSWORD : "(yok - acik ag)"));
  Serial.println("  Adres     : http://" + AP_IP.toString());
  Serial.println("  Baglaninca kurulum sayfasi kendiliginden acilir.");
  Serial.println("--------------------------------");

  // LED dili: kırmızı/yeşil dönüşümlü = kurulum modu. Hiçbir hata
  // deseni yeşil kullanmadığı için bu desen başka hiçbir şeye benzemez.
  geriBildirimKurulumModu();

  uint8_t sonIstemci = 0;
  for (;;) {
    s_dns.processNextRequest();
    s_web.handleClient();
    ledTick();
    audioTick();

    // Telefon bağlandığında kısa bir bip — kullanıcı doğru ağa
    // girdiğini ekrana bakmadan anlar.
    const uint8_t istemci = WiFi.softAPgetStationNum();
    if (istemci != sonIstemci) {
      if (istemci > sonIstemci) {
        Serial.printf("[PORTAL] Istemci baglandi (%u)\n", istemci);
        playUyariSesi();
      }
      sonIstemci = istemci;
    }

    if (s_yenidenBaslatAn && (millis() - s_yenidenBaslatAn) > 1500UL) {
      s_web.stop();
      s_dns.stop();
      delay(100);
      esp_restart();
    }

    delay(2);   // FreeRTOS'a nefes aldır (WDT beslensin)
  }
}

// ============================================================
//  BOOT butonu  —  fabrika ayarlarına dönüş
//
//  ESP32 kartlarının üzerindeki BOOT/IO0 butonu GPIO0'a bağlıdır ve
//  basılıyken pini GND'ye çeker. GPIO0 bir strapping pinidir: AÇILIŞ
//  ANINDA basılı tutulursa kart bootloader'a girer (kod çalışmaz), o
//  yüzden sıfırlama yalnızca cihaz çalışırken basılı tutmayla yapılır.
// ============================================================
void setupButonInit() {
  pinMode(SETUP_BUTTON_PIN, INPUT_PULLUP);
}

void setupButonTick() {
  static unsigned long basildiAn = 0;
  static bool          onceki    = false;

  const bool          basili = (digitalRead(SETUP_BUTTON_PIN) == LOW);
  const unsigned long now    = millis();

  if (!basili) {                       // bırakıldı → sayaç sıfırlanır
    if (onceki && basildiAn && (now - basildiAn) < SETUP_RESET_HOLD_MS) {
      Serial.println("[KURULUM] Buton erken birakildi — sifirlama iptal");
    }
    onceki    = false;
    basildiAn = 0;
    return;
  }

  if (!onceki) {                       // basmaya yeni başladı
    onceki    = true;
    basildiAn = now;
    Serial.printf("[KURULUM] BOOT basildi — fabrika ayarlari icin %lu sn basili tutun\n",
                  SETUP_RESET_HOLD_MS / 1000UL);
    return;
  }

  if ((now - basildiAn) < SETUP_RESET_HOLD_MS) return;

  // ---- Süre doldu: sil ve yeniden başlat ----
  Serial.println("[KURULUM] Fabrika ayarlarina donuluyor...");
  geriBildirimSifirlama();
  settingsClear();
  geriBildirimBekle();    // ses/LED bitsin, kullanıcı geri bildirimi görsün
  delay(200);
  esp_restart();
}
