// ============================================================
//  settings.h  —  Kalıcı Ayarlar (NVS) — Bildirimler
//
//  v5: WiFi bilgileri, sunucu adresi ve API anahtarı artık config.h'de
//  DEĞİL. Kullanıcı bunları ilk açılışta kurulum portalinden girer
//  (portal.h) ve değerler ESP32'nin NVS (flash) alanında saklanır.
//  Kodun her yerinde tek kaynak bu yapıdır.
//
//  NEDEN: aynı firmware farklı sahalara/ağlara kurulabilsin, WiFi şifresi
//  ve API anahtarı kaynak koda gömülmesin, ağ değiştiğinde yeniden
//  derleme/yükleme gerekmesin.
// ============================================================
#ifndef SETTINGS_H
#define SETTINGS_H

#include <Arduino.h>

struct AppSettings {
  String wifiSsid;
  String wifiPass;
  String apiBaseUrl;    // "http://192.168.1.50:3100" — sonda / YOK
  String apiKey;

  // kurulum tamamlandı mı (portalden en az bir kez kaydedildi mi)
  bool   configured;

  // kaydedilen bilgilerle en az bir kez GERÇEKTEN bağlanıldı mı.
  // false iken bağlantı kurulamazsa cihaz portale geri döner — yanlış
  // şifre girildiğinde kullanıcı dışarıda kalmasın diye. true olduktan
  // sonra bağlantı kopmaları portali AÇMAZ (AP geçici kapalı olabilir).
  bool   verified;
};

extern AppSettings ayarlar;

// Açılışta bir kez — NVS'ten okur. Kayıt yoksa configured=false döner.
void settingsLoad();

// Portalden gelen bilgileri yazar (verified=false, configured=true yapar).
// Dönüş: NVS yazımı başarılı mı.
bool settingsSave(const String &ssid, const String &pass,
                  const String &url,  const String &key);

// İlk başarılı bağlantıda çağrılır — bir daha portale düşülmesin diye.
// Zaten verified ise NVS'e dokunmaz (gereksiz flash yazımı yok).
void settingsMarkVerified();

// Fabrika ayarlarına dön — BOOT butonu ile tetiklenir.
void settingsClear();

#endif // SETTINGS_H
