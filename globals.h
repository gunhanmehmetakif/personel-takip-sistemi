// ============================================================
//  globals.h  —  Tüm Global Nesne ve Değişken Bildirimleri (extern)
//  Tanımlamalar globals.cpp içindedir.
// ============================================================
#ifndef GLOBALS_H
#define GLOBALS_H

#include <Arduino.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <MFRC522.h>
#include <WiFi.h>
#include <time.h>
#include "config.h"

// ==================== Donanım Nesneleri ====================
extern TFT_eSPI   tft;
extern MFRC522    rfid;

// ==================== Admin UID Listesi ====================
extern const char* ADMIN_UIDS[ADMIN_UIDS_COUNT];

// ==================== Sistem Durumu ====================
extern String         lastCardUID;
extern String         lastCardType;
extern unsigned long  lastReadTime;
extern int            cardCount;
extern bool           serverAvailable;
extern bool           timeReady;

// ==================== Ekran Güncelleme Takibi ====================
extern bool lastWifiStatus;
extern bool lastServerStatus;
extern bool lastTimeStatus;
extern int  lastMinute;

#endif // GLOBALS_H
