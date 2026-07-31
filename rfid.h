// ============================================================
//  rfid.h  —  RFID Modülü — Fonksiyon Bildirimleri
// ============================================================
#ifndef RFID_H
#define RFID_H

#include "globals.h"

// RFID başlatma (setup'ta bir kez)
void initRFID();

// UID okuma & formatlama
String formatUID(const MFRC522 &reader);

// Kart tipi metni
String getCardType(MFRC522::PICC_Type piccType);

// Kartı durdur (oturum kapat)
void haltRFID();

// Sağlık monitörü — loop'tan periyodik çağrılır
bool rfidHealthy();          // VersionReg oku; 0x00/0xFF ise false
void rfidEnsureHealthy();    // Sağlıksızsa PCD_Init + anten aç + doğrula

#endif // RFID_H
