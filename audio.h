// ============================================================
//  audio.h  —  Hoparlör / Ses Modülü — Fonksiyon Bildirimleri
// ============================================================
#ifndef AUDIO_H
#define AUDIO_H

#include "globals.h"

// Ham ton üret (frekans Hz, süre ms)
void playTone(int frequency, int duration);

// Hazır sesler
void playStartupSound();    // Açılış melodisi
void playCardReadSound();   // Kart okundu — hoş geldiniz / güle güle
void playErrorSound();      // Hata
void playSuccessSound();    // Başarı (admin UID)

#endif // AUDIO_H
