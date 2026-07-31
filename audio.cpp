// ============================================================
//  audio.cpp  —  Hoparlör / Ses Modülü Implementasyonu
// ============================================================
#include "audio.h"

// ============================================================
//  playTone()  —  Yazılım PWM ile hoparlörden tek ton çıkar
// ============================================================
void playTone(int frequency, int duration) {
  if (frequency <= 0 || duration <= 0) return;
  long halfPeriod = 500000L / frequency;          // mikrosaniye
  long cycles     = (long)frequency * duration / 1000;
  for (long i = 0; i < cycles; i++) {
    digitalWrite(SPEAKER_PIN, HIGH);
    delayMicroseconds(halfPeriod);
    digitalWrite(SPEAKER_PIN, LOW);
    delayMicroseconds(halfPeriod);
  }
}

// ============================================================
//  Hazır sesler
// ============================================================
void playStartupSound() {
  playTone(800,  180); delay(40);
  playTone(1000, 180); delay(40);
  playTone(1200, 260);
}

void playCardReadSound() {
  playTone(1500, 140); delay(80);
  playTone(1500, 140);
}

void playErrorSound() {
  playTone(300, 500);
}

void playSuccessSound() {
  for (int f = 800; f <= 1200; f += 50) playTone(f, 40);
}
