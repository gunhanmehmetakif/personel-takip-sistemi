// ============================================================
//  audio.h  —  Hoparlör / Ses Modülü — Fonksiyon Bildirimleri
//
//  v3'te playTone() digitalWrite + delayMicroseconds ile yazılım PWM
//  üretiyordu: yarım saniyelik bir hata sesi ana döngüyü yarım saniye
//  tamamen durduruyordu. Artık ESP32'nin LEDC donanım PWM'i kullanılıyor
//  ve melodi audioTick() ile nota nota ilerletiliyor — çalarken CPU boşta.
// ============================================================
#ifndef AUDIO_H
#define AUDIO_H

#include <Arduino.h>

// Melodi adımı — hz == 0 ise o kadar süre sessizlik
struct Nota {
  uint16_t hz;
  uint16_t ms;
};

void audioInit();
void audioTick();     // loop'tan çağrılır, hiç bloklamaz
bool audioBusy();     // melodi çalıyor mu
void audioStop();     // çalanı kes, hoparlörü sustur

// Hazır sesler
void playAcilisSesi();    // açılış melodisi
void playDogruSesi();     // kart okundu — giriş/çıkış OK
void playHataSesi();      // yetkisiz / bilinmeyen / sunucuya ulaşılamadı
void playUyariSesi();     // saat yok — okuma reddedildi
void playKutlamaSesi();   // doğum günü

#endif // AUDIO_H
