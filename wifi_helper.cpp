// ============================================================
//  wifi_helper.cpp  —  WiFi, NTP ve Tarih/Saat Implementasyonu
//
//  TASARIM NOTU — neden elle yeniden bağlanma döngüsü YOK:
//
//  ESP32 sürücüsü kopan bağlantıyı zaten kendi başına toparlar. Çekirdek
//  içinde (STA.cpp) _autoReconnect varsayılan olarak true'dur ve sürücü,
//  NO_AP_FOUND / BEACON_TIMEOUT / HANDSHAKE_TIMEOUT dahil bütün geçici
//  kopma sebeplerinde otomatik olarak yeniden bağlanır. Otomatik toparlamanın
//  KAPANDIĞI tek durum WIFI_REASON_ASSOC_LEAVE'dir ("gönüllü kopma") — ve
//  bunu üreten şey WiFi.disconnect() çağrısıdır.
//
//  Eski kod her denemede WiFi.disconnect(true) çağırıyordu; yani sürücüyü
//  tam olarak kendi kurtarma mekanizmasının devre dışı kaldığı duruma
//  sokuyor, sonra ana döngüyü saniyelerce bloklayarak elle bağlanmaya
//  çalışıyordu. Bu, toparlanmayı hızlandırmak yerine yavaşlatıyordu.
//
//  Artık sürücüye karışmıyoruz. Bağlantı uzun süre (WIFI_NUDGE_FIRST_MS)
//  geri gelmezse yalnızca begin() ile nazikçe dürtüyor ve aralığı katlayarak
//  büyütüyoruz. Ana döngü hiçbir noktada Wi-Fi için bloklanmıyor.
// ============================================================
#include "wifi_helper.h"
#include "api_client.h"   // checkServerHealth()
#include "settings.h"     // ayarlar.wifiSsid / wifiPass — v5: kimlik bilgileri
                          // artık config.h'de değil, NVS'te (kurulum portali)
#include <esp_system.h>   // esp_restart()

// ---- Olay görevi ile ana döngü arasında paylaşılan durum ----
// UYARI: WiFi olayları AYRI bir FreeRTOS görevinde çalışır. Bu geri
// çağrımlardan donanıma (LED / hoparlör / I2C) ASLA dokunulmaz — onları
// ana döngü sürüyor, araya girmek deseni ve PN532 iletişimini bozar.
// Olaylar yalnızca bayrak set eder; geri bildirim statusTick() içinde,
// ana döngüden yapılır.
static volatile bool          s_needTimeSync = false;
static volatile unsigned long s_downSince    = 0;
static bool                   s_eventsReady  = false;

// ============================================================
//  onWiFiEvent()  —  Sürücü olayları (ayrı görevde çalışır!)
// ============================================================
static void onWiFiEvent(arduino_event_id_t event, arduino_event_info_t info) {
  switch (event) {
    case ARDUINO_EVENT_WIFI_STA_GOT_IP:
      Serial.printf("[WIFI] Baglandi — IP %s  RSSI %d dBm  kanal %d\n",
                    WiFi.localIP().toString().c_str(),
                    (int)WiFi.RSSI(), (int)WiFi.channel());
      s_downSince    = 0;
      s_needTimeSync = true;   // IP geldi — NTP'yi ana döngüde başlat
      break;

    case ARDUINO_EVENT_WIFI_STA_DISCONNECTED: {
      // Sebep kodu, "Wi-Fi neden düşüyor" sorusunun doğrudan cevabıdır:
      //   201 NO_AP_FOUND      → AP kapalı / menzil dışı / yanlış SSID
      //   200 BEACON_TIMEOUT   → sinyal zayıf, AP duyulmuyor
      //    15 4WAY_HANDSHAKE.. → şifre yanlış veya sinyal çok zayıf
      //     8 ASSOC_LEAVE      → bağlantı bilerek kapatıldı
      const uint8_t reason = info.wifi_sta_disconnected.reason;
      if (s_downSince == 0) s_downSince = millis();
      Serial.printf("[WIFI] Koptu — sebep %u (%s)\n", reason,
                    WiFi.STA.disconnectReasonName((wifi_err_reason_t)reason));
      break;
    }

    case ARDUINO_EVENT_WIFI_STA_LOST_IP:
      if (s_downSince == 0) s_downSince = millis();
      Serial.println("[WIFI] IP kaybedildi");
      break;

    default:
      break;
  }
}

// ============================================================
//  connectWiFi()  —  setup()'ta bir kez: kur, bağlan, kısa süre bekle
// ============================================================
bool connectWiFi(uint32_t timeoutMs) {
  if (ayarlar.wifiSsid.isEmpty()) {
    // Kurulum yapılmadan buraya gelinmemeli; gelinirse begin("") çağırıp
    // sürücüyü boş SSID ile döngüye sokmaktansa açıkça hata verilir.
    Serial.println("[WIFI] Ayarlarda SSID yok — kurulum yapilmamis");
    return false;
  }

  if (!s_eventsReady) {
    // Kimlik bilgileri NVS'ten (kurulum portali) geliyor; sürücünün ayrıca
    // kendi kopyasını yazmasına gerek yok, flash'ı gereksiz yıpratır.
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    // Güç tasarrufu açıkken ESP32 beacon'lar arasında uyur; gecikme 100–300
    // ms'ye fırlar ve paket kaybı olur. Cihaz prizden beslendiği için kapalı.
    WiFi.setSleep(false);
    WiFi.setAutoReconnect(true);   // zaten varsayılan — niyeti açıkça belgeler
    WiFi.onEvent(onWiFiEvent);
    s_eventsReady = true;
  }

  Serial.print("WiFi baglaniliyor (SSID: " + ayarlar.wifiSsid + ")");
  WiFi.begin(ayarlar.wifiSsid.c_str(), ayarlar.wifiPass.c_str());

  const uint32_t start = millis();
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
  // Başarısızlık ölümcül değil: sürücü arka planda denemeye devam eder,
  // maintainConnectivity() bağlantı gelince ekranı günceller.
  Serial.println("WiFi baglanamadi — surucu arka planda denemeye devam edecek.");
  return false;
}

// ============================================================
//  setupTime()  —  NTP senkronunu başlat, açılışta kısa süre bekle
//  SNTP arka planda çalışmaya devam eder; loop'ta BEKLENMEZ.
// ============================================================
bool setupTime(uint32_t timeoutMs) {
  configTime(GMT_OFFSET_SEC, DST_OFFSET_SEC, NTP_SERVER, NTP_SERVER2, NTP_SERVER3);
  s_needTimeSync = false;

  tm ti{};
  const uint32_t start = millis();
  Serial.print("NTP bekleniyor");
  while ((millis() - start) < timeoutMs) {
    if (getLocalTime(&ti, 0)) {
      char buf[32];
      strftime(buf, sizeof(buf), "%d.%m.%Y %H:%M:%S", &ti);
      Serial.println(" OK — " + String(buf));
      return true;
    }
    delay(250);
    Serial.print(".");
  }
  Serial.println(" henuz yok — senkron arka planda suruyor");
  return false;
}

// ============================================================
//  maintainConnectivity()  —  loop'tan çağrılır, HİÇ BLOKLAMAZ
// ============================================================
// Son /health denemesinin (veya sunucuyla son temasın) zamanı.
// deferHealthCheck() ile api_client.cpp'den de ötelenebilir.
static unsigned long s_lastHealthCheck = 0;

void deferHealthCheck() {
  s_lastHealthCheck = millis();
}

void maintainConnectivity() {
  const unsigned long now       = millis();
  const bool          connected = (WiFi.status() == WL_CONNECTED);

  // ---- Wi-Fi ----
  // Sürücü kendi toparlar (bkz. dosya başındaki tasarım notu). Burada
  // ASLA disconnect() çağrılmaz; sadece uzun süre düzelmezse begin() ile
  // dürtülür ve aralık katlanarak büyür. Hiçbir bekleme döngüsü yok.
  static unsigned long s_lastNudge     = 0;
  static unsigned long s_nudgeInterval = WIFI_NUDGE_FIRST_MS;

  if (connected) {
    s_lastNudge     = 0;
    s_nudgeInterval = WIFI_NUDGE_FIRST_MS;
    // Portalden girilen bilgilerle gerçekten bağlanıldı — bir daha kurulum
    // moduna düşülmesin diye kalıcı olarak işaretle. Zaten işaretliyse
    // fonksiyon hiçbir şey yazmaz (bkz. settings.cpp).
    settingsMarkVerified();
  } else {
    if (s_downSince == 0) s_downSince = now;   // olay kaçırıldıysa güvence
    const unsigned long downFor = now - s_downSince;
    const unsigned long since   = s_lastNudge ? (now - s_lastNudge) : downFor;

    if (downFor >= WIFI_NUDGE_FIRST_MS && since >= s_nudgeInterval) {
      Serial.printf("[WIFI] %lu sn'dir kopuk — yeniden baglanma denemesi\n",
                    downFor / 1000UL);
      WiFi.begin(ayarlar.wifiSsid.c_str(),
                 ayarlar.wifiPass.c_str());   // disconnect() YOK — kasıtlı
      s_lastNudge      = now;
      s_nudgeInterval *= 2;
      if (s_nudgeInterval > WIFI_NUDGE_MAX_MS) s_nudgeInterval = WIFI_NUDGE_MAX_MS;
    }
  }

  // Wi-Fi durum değişimi ayrıca burada bildirilmez: onWiFiEvent() zaten
  // bağlanma/kopma satırını seri porta yazıyor, statusTick() de LED
  // desenini değiştirip [DURUM] satırını basıyor.

  // ---- NTP ----
  // configTime() yalnızca IP alındığında bir kez çağrılır; senkronu SNTP
  // arka planda sürdürür. Eskiden buradaki setupTime() ana döngüyü 20
  // saniyeye kadar bloklayabiliyordu.
  if (connected && s_needTimeSync) {
    s_needTimeSync = false;
    configTime(GMT_OFFSET_SEC, DST_OFFSET_SEC, NTP_SERVER, NTP_SERVER2, NTP_SERVER3);
    Serial.println("[NTP] Senkron baslatildi (arka planda)");
  }

  // Saat hazır mı — bloklamadan, saniyede bir bak
  if (connected && !timeReady) {
    static unsigned long lastTimePoll = 0;
    if ((now - lastTimePoll) >= NTP_POLL_MS) {
      lastTimePoll = now;
      tm ti{};
      if (getLocalTime(&ti, 0)) {
        timeReady = true;
        char buf[32];
        strftime(buf, sizeof(buf), "%d.%m.%Y %H:%M:%S", &ti);
        Serial.println("[NTP] Saat senkron OK — " + String(buf));
      }
    }
  }

  // PC sunucu — periyodik canlılık kontrolü (hem yukarı hem aşağı geçişi yakalar).
  // Çıkarma ile karşılaştırılır; millis() taşmasında da doğru çalışır.
  // checkServerHealth() içindeki deferHealthCheck() sayacı günceller, ayrıca
  // başarılı bir kart okuması da sayacı öteler (bkz. sendScan).
  if (connected && (now - s_lastHealthCheck) >= HEALTH_INTERVAL_MS) {
    bool wasAvailable = serverAvailable;
    serverAvailable = checkServerHealth();
    if (serverAvailable != wasAvailable) {
      Serial.println(serverAvailable ? "[SUNUCU] Baglanti kuruldu"
                                     : "[SUNUCU] Baglanti yok");
      // LED deseni statusTick() tarafından bir sonraki turda değiştirilir.
    }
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
//  isoTimestamp()  —  PC API'sine gönderilen ISO 8601 zaman damgası
//  Türkiye sabit UTC+3 (DST yok) kullanıldığından ofset sabit yazılır.
//
//  v4 notu: twoDigits/dateYYYYMMDD/dateDDMMYYYY/timeHHMM yardımcıları
//  yalnızca TFT'deki saat ve tarih alanları için vardı; ekran kalkınca
//  kullanan kalmadığı için silindi. Kalan tek kullanıcı api_client.cpp.
//
//  snprintf yerine strftime: %d biçimlendiricisi derleyici için sınırsız
//  genişlikte olduğundan sabit tampon her boyutta "kesilebilir" uyarısı
//  veriyordu. strftime taşmada 0 döner ve alanları kendisi sınırlar.
// ============================================================
String isoTimestamp(const tm &ti) {
  char buf[32];
  if (strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%S+03:00", &ti) == 0) return String("");
  return String(buf);
}
