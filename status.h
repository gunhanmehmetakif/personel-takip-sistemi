// ============================================================
//  status.h  —  Sistem Durumu ve Geri Bildirim Dili — Bildirimler
//
//  TFT ekran kalktığı için ekranın taşıdığı BÜTÜN bilgi iki LED'in
//  renk + ritim diline sıkıştı. Bu modül o dilin tek sözlüğüdür:
//  hangi durumda hangi desenin, hangi olayda hangi LED+ses ikilisinin
//  çalacağı sadece burada tanımlıdır.
//
//  TEMEL KURAL: kırmızı = sorun, yeşil = olumlu sonuç. Hiçbir hata
//  sinyalinde yeşil yanmaz; hatalar birbirinden yalnızca flaş sayısı
//  ve ritimle ayrışır.
// ============================================================
#ifndef STATUS_H
#define STATUS_H

#include "globals.h"

// Bekleme durumları — öncelik sırasıyla, ilk eşleşen kazanır
enum SysDurum {
  DURUM_NORMAL,      // her şey yolunda            → LED'ler kapalı
  DURUM_UYARI,       // sunucu OK, başka sorun var → kırmızı 3 flaş
  DURUM_SUNUCU_YOK,  // WiFi var, sunucu yok       → kırmızı 2 flaş
  DURUM_WIFI_YOK     // WiFi yok                   → kırmızı 1 flaş
};

SysDurum    hesaplaDurum();          // bayraklardan durumu türet
SysDurum    aktifDurum();            // en son uygulanan durum
const char* durumAdi(SysDurum d);
void        statusTick();            // durum değiştiyse ambient deseni güncelle

// ---- Olay geri bildirimleri (LED + ses birlikte) ----
void geriBildirimAcilis();       // lamba testi + açılış melodisi
void geriBildirimGiris();        // yeşil sabit + doğru sesi
void geriBildirimCikis();        // yeşil 2 flaş + doğru sesi
void geriBildirimDogumGunu();    // yeşil 6 flaş + kutlama melodisi
void geriBildirimYetkisiz();     // kırmızı 4 flaş + hata sesi
void geriBildirimBilinmeyen();   // kırmızı 2 uzun flaş + hata sesi
void geriBildirimSunucuYok();    // kırmızı 3 flaş + hata sesi
void geriBildirimSaatYok();      // kırmızı tek uzun flaş + uyarı sesi
void geriBildirimSifirlama();    // iki LED 3 flaş + hata sesi — fabrika ayarlarına dönüş

// Kurulum modu (captive portal) — kırmızı/yeşil dönüşümlü AMBIENT desen.
// Olay değil durum olduğu için portal kapanana (cihaz yeniden başlayana)
// kadar döner.
void geriBildirimKurulumModu();

// Çalan geri bildirim bitene kadar motorları döndür.
// SADECE setup() içinde kullanılır — loop() hiçbir zaman beklemez.
void geriBildirimBekle();

#endif // STATUS_H
