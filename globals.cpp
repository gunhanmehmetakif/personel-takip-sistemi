// ============================================================
//  globals.cpp  —  Global Nesne ve Değişken Tanımlamaları
//  Bu dosya yalnızca ONCE derlenir; her şeyin tek tanımı burada.
// ============================================================
#include "globals.h"

// ==================== Donanım Nesneleri ====================
// (irq, reset) yapıcısı Adafruit_PN532'nin I2C modudur; SDA/SCL, Wire'ın
// ESP32 varsayılanlarıdır (21 / 22) ve begin() içinde açılır.
Adafruit_PN532 nfc(PN532_IRQ_PIN, PN532_RESET_PIN);

// ==================== Sistem Durumu ====================
String        lastCardUID     = "";
unsigned long lastReadTime    = 0;
uint32_t      cardCount       = 0;
bool          serverAvailable = false;
bool          timeReady       = false;
bool          nfcOk           = false;
