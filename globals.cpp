// ============================================================
//  globals.cpp  —  Global Nesne ve Değişken Tanımlamaları
//  Bu dosya yalnızca ONCE derlenir; her şeyin tek tanımı burada.
// ============================================================
#include "globals.h"

// ==================== Donanım Nesneleri ====================
TFT_eSPI   tft;
MFRC522    rfid(SS_PIN, RST_PIN);

// ==================== Admin UID Listesi ====================
const char* ADMIN_UIDS[ADMIN_UIDS_COUNT] = {"CE6D7900", "41A6AC89"};

// ==================== Sistem Durumu ====================
String        lastCardUID       = "";
String        lastCardType      = "";
unsigned long lastReadTime      = 0;
int           cardCount         = 0;
bool          sdCardAvailable   = false;
bool          timeReady         = false;

// ==================== Auth / Token ====================
String        authToken         = "";
unsigned long tokenIssuedAt     = 0;   // millis() overflow-safe: elapsed = millis() - tokenIssuedAt
int           loginFails        = 0;
unsigned long loginBlockAt      = 0;   // millis() overflow-safe: elapsed = millis() - loginBlockAt

// ==================== Ekran Güncelleme Takibi ====================
bool lastWifiStatus  = false;
bool lastSdStatus    = false;
bool lastTimeStatus  = false;
int  lastMinute      = -1;
