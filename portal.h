// ============================================================
//  portal.h  —  İlk Kurulum Portali (captive portal) — Bildirimler
//
//  Cihazda ayar YOKKEN (veya BOOT butonuyla sıfırlandığında) ESP32 kendi
//  Wi-Fi ağını açar. Telefon/bilgisayar bu ağa bağlanınca işletim sistemi
//  "ağda oturum aç" bildirimiyle kurulum sayfasını KENDİLİĞİNDEN açar
//  (captive portal). Kullanıcı oradan:
//     1) etraftaki ağları tarar, birini seçip şifresini girer
//     2) PC sunucusunun adresini ve API anahtarını girer
//  Kaydettiğinde bilgiler NVS'e yazılır (settings.h) ve cihaz yeniden başlar.
//
//  Captive portal'ın çalışma mantığı: AP üzerinde bir DNS sunucusu her
//  alan adına cihazın kendi IP'sini (192.168.4.1) döndürür; işletim
//  sisteminin "internet var mı" yoklaması da 302 ile kurulum sayfasına
//  yönlendirilir. İşletim sistemi bunu "burada bir portal var" diye okur
//  ve tarayıcıyı açar.
// ============================================================
#ifndef PORTAL_H
#define PORTAL_H

#include <Arduino.h>

// Kurulum portalini açar ve GERİ DÖNMEZ: kullanıcı kaydı tamamlayana
// kadar kendi döngüsünde kalır, kayıttan sonra cihazı yeniden başlatır.
// sebep — seri porta basılan açıklama ("kurulum yapilmamis" gibi).
void portalBaslat(const char* sebep);

// ---- BOOT butonu (fabrika ayarlarına dönüş) ----
void setupButonInit();   // setup()'ta bir kez
void setupButonTick();   // loop()'tan çağrılır; hiç bloklamaz

#endif // PORTAL_H
