// ============================================================
//  audio.cpp  —  Hoparlör / Ses Modülü Implementasyonu (LEDC)
// ============================================================
#include "audio.h"
#include "config.h"

// ============================================================
//  Melodi tanımları
//  Frekanslar test sketch'inde hoparlörle doğrulanmış değerlerdir.
// ============================================================
static const Nota MELODI_ACILIS[]   = {{800, 180}, {0, 40}, {1000, 180}, {0, 40}, {1200, 260}};
static const Nota MELODI_DOGRU[]    = {{1000, 100}, {0, 20}, {1500, 150}};
static const Nota MELODI_HATA[]     = {{400, 150}, {0, 20}, {250, 200}};
static const Nota MELODI_UYARI[]    = {{600, 300}};
static const Nota MELODI_KUTLAMA[]  = {{1047, 120}, {0, 30}, {1319, 120}, {0, 30},
                                       {1568, 120}, {0, 30}, {2093, 260}};

// ---- Çalma durumu ----
static const Nota*   s_notalar  = nullptr;
static uint8_t       s_adet     = 0;
static uint8_t       s_idx      = 0;
static unsigned long s_notaBasi = 0;

// ============================================================
//  notaCal()  —  Tek notayı hoparlöre uygula
//  ledcWriteTone() frekansı kurar ve duty'yi %50 yapar; ses seviyesini
//  düşürmek için hemen ardından ledcWrite() ile duty ezilir.
// ============================================================
static void notaCal(const Nota &n) {
  if (n.hz == 0) {
    ledcWrite(SPEAKER_PIN, 0);
    return;
  }
  ledcWriteTone(SPEAKER_PIN, n.hz);
  ledcWrite(SPEAKER_PIN, SPEAKER_DUTY);
}

// ============================================================
//  melodiBaslat()  —  Diziyi kuyruğa al ve ilk notayı çal
//  notalar const ve static olmalı; motor sadece işaretçiyi saklar.
// ============================================================
static void melodiBaslat(const Nota* notalar, uint8_t adet) {
  if (!notalar || adet == 0) return;
  s_notalar  = notalar;
  s_adet     = adet;
  s_idx      = 0;
  s_notaBasi = millis();
  notaCal(notalar[0]);
}

void audioInit() {
  // ESP32 Arduino core 3.x: kanal seçimi otomatik, pin doğrudan verilir.
  ledcAttach(SPEAKER_PIN, 1000, SPEAKER_PWM_RES);
  ledcWrite(SPEAKER_PIN, 0);
}

void audioStop() {
  s_notalar = nullptr;
  s_adet    = 0;
  s_idx     = 0;
  ledcWrite(SPEAKER_PIN, 0);
}

bool audioBusy() { return s_notalar != nullptr; }

// ============================================================
//  audioTick()  —  loop'tan çağrılır; nota süresi dolduysa ilerlet
// ============================================================
void audioTick() {
  if (!s_notalar) return;

  const unsigned long now = millis();
  if (now - s_notaBasi < s_notalar[s_idx].ms) return;

  s_notaBasi = now;
  s_idx++;

  if (s_idx >= s_adet) { audioStop(); return; }
  notaCal(s_notalar[s_idx]);
}

// ============================================================
//  Hazır sesler
// ============================================================
void playAcilisSesi()  { melodiBaslat(MELODI_ACILIS,  sizeof(MELODI_ACILIS)  / sizeof(Nota)); }
void playDogruSesi()   { melodiBaslat(MELODI_DOGRU,   sizeof(MELODI_DOGRU)   / sizeof(Nota)); }
void playHataSesi()    { melodiBaslat(MELODI_HATA,    sizeof(MELODI_HATA)    / sizeof(Nota)); }
void playUyariSesi()   { melodiBaslat(MELODI_UYARI,   sizeof(MELODI_UYARI)   / sizeof(Nota)); }
void playKutlamaSesi() { melodiBaslat(MELODI_KUTLAMA, sizeof(MELODI_KUTLAMA) / sizeof(Nota)); }
