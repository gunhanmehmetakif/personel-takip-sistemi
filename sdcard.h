// ============================================================
//  sdcard.h  —  SD Kart Modülü — Fonksiyon Bildirimleri
// ============================================================
#ifndef SDCARD_H
#define SDCARD_H

#include "globals.h"

// Başlangıç: SD'yi bir kez mount et (setup'ta çağrılır)
bool initSD();

// Geriye uyumluluk wrapper'ları — artık no-op / mount durumu döner
// RC522'ye hiç dokunmaz; her ~30 çağrı noktası değişmeden çalışır
bool sdBeginForSPI();   // return sdCardAvailable
void sdEndForSPI();     // no-op

// Dizin & yapı kurulumu
bool ensureLogsFolder();
bool ensureSDStructure();    // /kayitlar/ + /Personeller.txt

// Devam kayıt satırı ekle: "UID,YYYY-MM-DD HH:MM:SS\n"
bool appendAttendanceLine(const String &uid, const tm &ti);

// Bugün bu UID kaç kez geçmiş? (append ÖNCESI çağrılır)
int  countUIDToday(const String &uid, const tm &ti);

#endif // SDCARD_H
