// ============================================================
//  led.h  —  LED Kontrol Yardımcıları (inline, .cpp gereksiz)
// ============================================================
#ifndef LED_H
#define LED_H

#include "globals.h"

// Tek LED aç/kapat/yanıp-söndür
inline void ledOn(int pin)  { if (pin >= 0) digitalWrite(pin, HIGH); }
inline void ledOff(int pin) { if (pin >= 0) digitalWrite(pin, LOW);  }

inline void ledBlink(int pin, int times, int onMs, int offMs) {
  if (pin < 0) return;
  for (int i = 0; i < times; ++i) {
    ledOn(pin);  delay(onMs);
    ledOff(pin); delay(offMs);
  }
}

#endif // LED_H
