// ============================================================
//  ESP32 RFID Personel Takip Sistemi — Ana Dosya
//
//  Modüler Yapı:
//    config.h          → Tüm sabitler ve pin tanımları
//    globals.h/.cpp    → Global nesneler ve değişkenler
//    settings.h/.cpp   → Kalıcı ayarlar (WiFi + sunucu bilgileri, NVS)
//    portal.h/.cpp     → İlk kurulum portali (captive portal) + BOOT butonu
//    portal_page.h     → Kurulum sayfasının gömülü HTML/CSS/JS'i
//    led.h/.cpp        → Bloklamayan LED desen motoru
//    audio.h/.cpp      → Bloklamayan hoparlör/melodi motoru (LEDC)
//    status.h/.cpp     → Sistem durumu + LED/ses geri bildirim dili
//    rfid.h/.cpp       → PN532 kart okuma + sağlık monitörü
//    text_utils.h/.cpp → Türkçe→ASCII dönüştürme (seri port çıktısı için)
//    api_client.h/.cpp → PC uygulaması ile HTTP API iletişimi (bkz. API.md)
//    wifi_helper.h/.cpp→ WiFi bağlantısı, NTP, tarih yardımcıları
//
//  v5: WiFi şifresi, sunucu adresi ve API anahtarı KAYNAK KODDAN ÇIKTI.
//  Cihaz ilk açılışta kendi Wi-Fi ağını açar ve telefondan girilen
//  bilgileri NVS'e yazar (portal.h). Sıfırlama: BOOT butonunu basılı tut.
//
//  v4: TFT ekran kaldırıldı, okuyucu RC522/SPI yerine PN532/I2C oldu.
//  Geri bildirimin tamamı kırmızı LED + yeşil LED + hoparlör üzerinden
//  verilir (durum sözlüğü: status.cpp). Ekran gittiği için hem LED hem
//  ses motoru bloklamaz; ana döngüdeki tek bekleme noktası sendScan()
//  HTTP çağrısıdır.
//
//  v3: Personel eşleme, yetki kontrolü, giriş/çıkış sayacı ve kayıt
//  tutma yerel ağdaki bir PC uygulamasında yapılıyor. ESP32 sadece kart
//  okuyup soran bir istemci; PC'ye ulaşılamazsa okuma kaybolur (API.md).
// ============================================================

#include "config.h"
#include "globals.h"
#include "settings.h"
#include "portal.h"
#include "led.h"
#include "audio.h"
#include "status.h"
#include "rfid.h"
#include "text_utils.h"
#include "api_client.h"
#include "wifi_helper.h"

static void kartIsle(const String &uid);

// ============================================================
//  setup()  —  Bir kez çalışır
// ============================================================
void setup() {
  Serial.begin(115200);
  delay(400);
  Serial.println("\n=== PERSONEL TAKIP SISTEMI v5 BASLIYOR ===");

  // LED ve hoparlör — her şeyden önce, açılış hatası da bildirilebilsin
  ledInit();
  audioInit();
  setupButonInit();

  // Kayıtlı WiFi + sunucu bilgilerini NVS'ten oku
  settingsLoad();

  // Lamba testi + açılış melodisi. Sonrasında bloklayan iş (portal veya
  // connectWiFi) başlayacağı için geri bildirimin BİTMESİ beklenir,
  // yoksa melodi tek notada donar.
  geriBildirimAcilis();
  geriBildirimBekle();

  // ---- Kurulum yapılmamışsa portal aç (GERİ DÖNMEZ) ----
  // PN532 bilerek daha sonra başlatılır: kurulum modunda kart okunmayacağı
  // için okuyucuyu beklemenin anlamı yok.
  if (!ayarlar.configured) {
    portalBaslat("kayitli ayar yok (ilk kurulum)");
  }

  // PN532 (I2C). Başarısız olursa ölümcül değil: nfcHealthTick() 10 sn'de
  // bir kurtarmayı dener, o sırada sistem kırmızı 3 flaş gösterir.
  initNFC();

  // Kurulumdan sonraki İLK açılışta bağlantı için daha uzun süre tanınır:
  // bu deneme başarısız olursa (çoğunlukla şifre yanlış) cihaz portale
  // geri döner, kullanıcı bilgileri düzeltebilir. Bağlantı bir kez
  // doğrulandıktan (ayarlar.verified) sonra bu yol kapanır — geçici bir
  // AP arızası cihazı kurulum moduna düşürmemeli.
  const uint32_t wifiTimeout = ayarlar.verified ? 15000UL : SETUP_VERIFY_MS;

  if (connectWiFi(wifiTimeout)) {
    settingsMarkVerified();
    timeReady = setupTime();
    Serial.println(timeReady ? "Saat senkron OK"
                             : "Saat henuz yok — senkron arka planda suruyor");

    Serial.println("Sunucu kontrol ediliyor...");
    serverAvailable = checkServerHealth();
    Serial.println(serverAvailable ? "Sunucu: baglanti OK" : "Sunucu: baglanti YOK");
  } else if (!ayarlar.verified) {
    // Yeni girilen bilgilerle hiç bağlanılamadı → kullanıcı dışarıda
    // kalmasın diye kurulum portali tekrar açılır (GERİ DÖNMEZ).
    portalBaslat("yeni girilen bilgilerle baglanilamadi (sifre hatali olabilir)");
  } else {
    Serial.println("WiFi baglanamadi — surucu arka planda denemeye devam edecek");
  }

  // İlk durum desenini kur
  statusTick();

  Serial.println("=========================");
  Serial.println("Sistem hazir!");
  Serial.println("  WiFi   : " + String(WiFi.isConnected() ? WiFi.localIP().toString() : String("YOK")));
  Serial.println("  NTP    : " + String(timeReady       ? "OK" : "YOK"));
  Serial.println("  Sunucu : " + String(serverAvailable ? "OK" : "YOK"));
  Serial.println("  PN532  : " + String(nfcOk           ? "OK" : "YOK"));
  Serial.println("=========================");
}

// ============================================================
//  loop()  —  Sürekli çalışır, hiçbir yerde delay() yok
// ============================================================
void loop() {
  // BOOT butonu — SETUP_RESET_HOLD_MS basılı tutulursa ayarları silip
  // kurulum moduna döner. Her şeyden önce bakılır ki cihaz sunucuya
  // ulaşamaz haldeyken bile sıfırlanabilsin.
  setupButonTick();

  // WiFi / NTP / PC sunucu bağlantısını non-blocking sürdür
  maintainConnectivity();

  // Durum → LED deseni; motorları ilerlet
  statusTick();
  ledTick();
  audioTick();

  // PN532 sağlık monitörü
  nfcHealthTick();

  // Bir geri bildirim çalarken kart taranmaz: readPassiveTargetID()
  // NFC_READ_TIMEOUT kadar bloklar ve çalan melodinin notalarını uzatır.
  if (audioBusy() || ledEventBusy()) return;

  String cardUID;
  if (!nfcReadUID(cardUID)) return;

  kartIsle(cardUID);
}

// ============================================================
//  kartIsle()  —  Okunan kartı PC'ye sor, sonucu LED+sesle bildir
// ============================================================
static void kartIsle(const String &uid) {
  Serial.println("Kart: " + uid);

  // Saat zorunlu — yoksa kart reddedilir.
  // getLocalTime()'a 0 verilir: saat hazır değilken beklemenin faydası yok,
  // senkron zaten arka planda (SNTP) sürüyor.
  tm nowTI{};
  if (!timeReady || !getLocalTime(&nowTI, 0)) {
    Serial.println("[UYARI] Saat yok - kayit atlandi");
    geriBildirimSaatYok();
    return;
  }

  // PC uygulamasına sor: kim bu, giriş mi çıkış mı, doğum günü mü (API.md)
  ScanResult r = sendScan(uid, nowTI);

  if (!r.success) {
    Serial.println("[API] Sunucuya ulasilamadi - kayit YOK");
    geriBildirimSunucuYok();
    return;
  }

  if (r.status == "ok") {
    cardCount++;
    const String isim = turkishToAscii(r.name);

    if (r.birthday) {
      Serial.println("Dogum gunun kutlu olsun: " + isim);
      geriBildirimDogumGunu();
    } else if (r.action == "giris") {
      Serial.println("Hos geldiniz: " + isim);
      geriBildirimGiris();
    } else {
      Serial.println("Gule gule: " + isim);
      geriBildirimCikis();
    }
  } else if (r.status == "unauthorized") {
    Serial.println("Yetki yok: " + turkishToAscii(r.name));
    geriBildirimYetkisiz();
  } else {
    Serial.println("Bilinmeyen kart - sistemde kayitli degil");
    geriBildirimBilinmeyen();
  }

  // Seri porta kayıt özeti
  char timebuf[20];
  strftime(timebuf, sizeof(timebuf), "%Y-%m-%d %H:%M:%S", &nowTI);
  Serial.println("=== KART OKUNDU ===");
  Serial.println("UID   : " + uid);
  Serial.println("Saat  : " + String(timebuf));
  Serial.println("Durum : " + r.status + (r.name.length() ? " (" + r.name + ")" : ""));
  Serial.println("Toplam: " + String(cardCount));
  Serial.println("==================");
}
