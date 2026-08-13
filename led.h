// ============================================================
//  led.h  —  Bloklamayan LED Desen Motoru — Bildirimler
//
//  v3'te ledBlink() delay() ile çalışıyordu: bir hata deseni yanıp
//  sönerken ana döngü tamamen duruyor, kart okunamıyor ve durum LED'i
//  donuyordu. Ekran kalktığı ve TÜM geri bildirim iki LED'e sıkıştığı
//  için artık bu kabul edilemez — motor adım adım, ledTick() ile ilerler.
//
//  İki katman vardır:
//    ambient : sürekli tekrar eden arka plan deseni (sistem durumu)
//    event   : tek seferlik olay deseni (kart okundu, hata...)
//  Bir event çalarken ambient bastırılır; event bitince motor kendiliğinden
//  ambient desenine geri döner.
// ============================================================
#ifndef LED_H
#define LED_H

#include <Arduino.h>

// Desen adımlarındaki LED maskesi (bit0 = kırmızı, bit1 = yeşil)
#define LED_M_YOK      0x00
#define LED_M_KIRMIZI  0x01
#define LED_M_YESIL    0x02
#define LED_M_IKISI    0x03   // maske sözlüğünü tamamlar; hiçbir desen kullanmıyor:
                              // hata sinyallerinde yeşilin yanması "başarılı" diye
                              // okunduğu için tüm hatalar saf kırmızıya alındı
                              // (bkz. status.cpp — temel kural)

struct LedAdim {
  uint8_t  mask;   // bu adımda hangi LED'ler yanacak
  uint16_t ms;     // adımın süresi
};

struct LedDeseni {
  const LedAdim* adimlar;
  uint8_t        sayi;
  bool           tekrar;   // true = sonsuz döngü (ambient), false = tek seferlik (event)
};

void ledInit();
void ledSetAmbient(const LedDeseni* d);  // nullptr = ikisi de kapalı
void ledPlayEvent(const LedDeseni* d);   // ambient'i geçici bastırır
void ledTick();                          // loop'tan çağrılır, hiç bloklamaz
bool ledEventBusy();                     // bir olay deseni çalıyor mu

#endif // LED_H
