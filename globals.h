// ============================================================
//  globals.h  —  Tüm Global Nesne ve Değişken Bildirimleri (extern)
//  Tanımlamalar globals.cpp içindedir.
// ============================================================
#ifndef GLOBALS_H
#define GLOBALS_H

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_PN532.h>
#include <WiFi.h>
#include <time.h>
#include "config.h"

// ==================== Donanım Nesneleri ====================
extern Adafruit_PN532 nfc;

// ==================== Sistem Durumu ====================
// Bu dört bayrak, status.cpp'nin LED desenini seçerken baktığı tek girdidir.
extern String         lastCardUID;      // çift okuma önleme
extern unsigned long  lastReadTime;     // çift okuma önleme
extern uint32_t       cardCount;        // açılıştan beri işlenen başarılı okuma
extern bool           serverAvailable;  // PC sunucusuna ulaşılabiliyor mu
extern bool           timeReady;        // NTP senkronu tamam mı
extern bool           nfcOk;            // PN532 cevap veriyor mu

#endif // GLOBALS_H
