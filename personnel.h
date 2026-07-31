// ============================================================
//  personnel.h  —  Personel Eşleme Modülü — Bildirimler
// ============================================================
#ifndef PERSONNEL_H
#define PERSONNEL_H

#include "globals.h"
#include "sdcard.h"

// Personel kaydı
struct Person {
  bool   ok;      // Eşleşme bulundu mu?
  bool   deleted; // Silindi.txt'te var mı? (işten çıkarılmış)
  String id;      // RFID UID
  String name;    // Ad Soyad
  String birth;   // GG.AA formatı  (örn: 03.12)
};

// SD karttaki Personeller.txt içinde UID'ye göre ara
Person findPersonByUID(const String &uid);

// UID, Silindi.txt içinde var mı?
bool isUIDDeleted(const String &uid);

// SD zaten açıkken çağrılacak "ham" sürümler (sdBeginForSPI/sdEndForSPI çağırmaz)
Person findPersonByUIDRaw(const String &uid);
bool   isUIDDeletedRaw(const String &uid);

// Türkçe karakterleri ASCII'ye dönüştür (TFT için)
String turkishToAscii(const String &in);

#endif // PERSONNEL_H
