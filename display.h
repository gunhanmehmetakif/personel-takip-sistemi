// ============================================================
//  display.h  —  TFT Ekran Modülü — Fonksiyon Bildirimleri
// ============================================================
#ifndef DISPLAY_H
#define DISPLAY_H

#include "globals.h"

// Ana arayüz çizimi
void drawInterface();
void drawHomeStatic();
void updateUIFrame();

// Alt bileşenler
void drawClockArea();
void drawStatusChips();
void drawPromptArea();

// Yardımcı çizim fonksiyonları
void drawChip(int x, int y, int w, int h, const String &label, uint16_t fg, uint16_t bg);
void drawStatusChip(int x, int y, int w, int h, const String &label, const String &status, uint16_t statusColor);
void drawMessage(const String &line1, const String &line2, uint16_t color);

// Mesaj / bilgi gösterimi
void showStatus(const String &msg, uint16_t color = COLOR_WARN);
void showIP3s();
void birthdayCelebrate(const String &asciiName);

// Periyodik ekran güncellemesi (loop'tan çağrılır)
void checkAndUpdateDisplay();

#endif // DISPLAY_H
