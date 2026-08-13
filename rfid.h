// ============================================================
//  rfid.h  —  PN532 NFC Okuyucu Modülü — Fonksiyon Bildirimleri
//  (v4: RC522/SPI yerine PN532/I2C — dosya adı geçmişle uyumlu kaldı)
// ============================================================
#ifndef RFID_H
#define RFID_H

#include "globals.h"

// PN532 başlatma (setup'ta bir kez). nfcOk bayrağını kurar.
bool initNFC();

// Kart tarama. NFC_POLL_MS aralığında yoklar; yeni bir kart okunduysa
// UID'yi uidOut'a yazıp true döner. Aynı kart CARD_REPEAT_MS içinde
// tekrar işlenmez (çift kayıt önleme).
bool nfcReadUID(String &uidOut);

// Sağlık monitörü — loop'tan çağrılır, NFC_HEALTH_MS aralığında
// firmware doğrular ve gerekirse modülü yeniden başlatır.
void nfcHealthTick();

#endif // RFID_H
