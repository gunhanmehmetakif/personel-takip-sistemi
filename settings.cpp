// ============================================================
//  settings.cpp  —  Kalıcı Ayarlar (NVS) Implementasyonu
//
//  Preferences kütüphanesi ESP32 core ile birlikte gelir; arka planda
//  NVS bölümünü kullanır. Anahtar isimleri en fazla 15 karakter olabilir.
//
//  Flash ömrü notu: NVS aşındırma dengelemesi (wear leveling) yapar ama
//  yine de gereksiz yazımdan kaçınılır — settingsMarkVerified() değer
//  zaten true ise hiçbir şey yazmaz.
// ============================================================
#include "settings.h"
#include <Preferences.h>

static const char* NVS_AD = "pts";   // namespace

AppSettings ayarlar;

// ============================================================
//  settingsLoad()  —  Açılışta bir kez
// ============================================================
void settingsLoad() {
  Preferences p;
  // true = salt okunur. Namespace hiç yoksa begin() false döner; bu
  // "henüz hiç kurulum yapılmamış" demektir, hata değildir.
  if (!p.begin(NVS_AD, true)) {
    ayarlar = AppSettings{};
    Serial.println("[AYAR] NVS bos — kurulum yapilmamis");
    return;
  }

  ayarlar.wifiSsid   = p.getString("ssid", "");
  ayarlar.wifiPass   = p.getString("pass", "");
  ayarlar.apiBaseUrl = p.getString("url",  "");
  ayarlar.apiKey     = p.getString("key",  "");
  ayarlar.configured = p.getBool("cfg", false);
  ayarlar.verified   = p.getBool("ver", false);
  p.end();

  // Bayrak var ama alanlar boşsa kayıt bozulmuş demektir — kurulum yok say.
  if (ayarlar.configured &&
      (ayarlar.wifiSsid.isEmpty() || ayarlar.apiBaseUrl.isEmpty())) {
    Serial.println("[AYAR] Kayit eksik/bozuk — kurulum yapilmamis sayiliyor");
    ayarlar.configured = false;
  }

  if (ayarlar.configured) {
    // Şifre ve API anahtarı seri porta ASLA basılmaz.
    Serial.println("[AYAR] Yuklendi — SSID: " + ayarlar.wifiSsid +
                   "  Sunucu: " + ayarlar.apiBaseUrl +
                   "  dogrulanmis: " + String(ayarlar.verified ? "evet" : "hayir"));
  } else {
    Serial.println("[AYAR] Kurulum yapilmamis");
  }
}

// ============================================================
//  settingsSave()  —  Portalden gelen bilgileri yaz
// ============================================================
bool settingsSave(const String &ssid, const String &pass,
                  const String &url,  const String &key) {
  Preferences p;
  if (!p.begin(NVS_AD, false)) {
    Serial.println("[AYAR] NVS acilamadi — KAYIT BASARISIZ");
    return false;
  }

  p.putString("ssid", ssid);
  p.putString("pass", pass);
  p.putString("url",  url);
  p.putString("key",  key);
  p.putBool("cfg", true);
  p.putBool("ver", false);   // yeni bilgiler henüz denenmedi
  p.end();

  ayarlar.wifiSsid   = ssid;
  ayarlar.wifiPass   = pass;
  ayarlar.apiBaseUrl = url;
  ayarlar.apiKey     = key;
  ayarlar.configured = true;
  ayarlar.verified   = false;

  Serial.println("[AYAR] Kaydedildi — SSID: " + ssid + "  Sunucu: " + url);
  return true;
}

// ============================================================
//  settingsMarkVerified()  —  İlk başarılı bağlantıda
// ============================================================
void settingsMarkVerified() {
  if (ayarlar.verified) return;   // gereksiz flash yazımı yok

  Preferences p;
  if (!p.begin(NVS_AD, false)) return;
  p.putBool("ver", true);
  p.end();

  ayarlar.verified = true;
  Serial.println("[AYAR] Baglanti dogrulandi — bilgiler kalici olarak kabul edildi");
}

// ============================================================
//  settingsClear()  —  Fabrika ayarları (BOOT butonu)
// ============================================================
void settingsClear() {
  Preferences p;
  if (p.begin(NVS_AD, false)) {
    p.clear();
    p.end();
  }
  ayarlar = AppSettings{};
  Serial.println("[AYAR] TUM AYARLAR SILINDI — kurulum portali acilacak");
}
