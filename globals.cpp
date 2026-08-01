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
bool          serverAvailable   = false;
bool          timeReady         = false;

// ==================== Ekran Güncelleme Takibi ====================
bool lastWifiStatus   = false;
bool lastServerStatus = false;
bool lastTimeStatus   = false;
int  lastMinute       = -1;
