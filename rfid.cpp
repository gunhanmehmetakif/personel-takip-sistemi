// ============================================================
//  rfid.cpp  —  RFID Modülü Implementasyonu
// ============================================================
#include "rfid.h"

// Açılışta PCD_Init başarılı oldu mu?
// false ise sağlık monitörü chip hazır olunca tam init uygular.
static bool rfidInitOk = false;

// ============================================================
//  initRFID()  —  SPI + MFRC522 başlat (setup'ta bir kez)
// ============================================================
void initRFID() {
  rfid.PCD_Init();
  delay(100);
  rfid.PCD_AntennaOn();
  rfid.PCD_SetAntennaGain(rfid.RxGain_max);

  byte ver = rfid.PCD_ReadRegister(rfid.VersionReg);
  rfidInitOk = (ver != 0x00 && ver != 0xFF);

  Serial.print("RFID Firmware: 0x");
  Serial.print(ver, HEX);
  if      (ver == 0x91 || ver == 0x92) Serial.println(" (RC522 OK)");
  else if (ver == 0x00 || ver == 0xFF) Serial.println(" (guc-acilis bekleniyor — saglik monitoru devralacak)");
  else                                  Serial.println(" (bilinmeyen surum — devam ediliyor)");
}

// ============================================================
//  formatUID()  —  Byte dizisini "CE6D7900" formatına çevir
// ============================================================
String formatUID(const MFRC522 &reader) {
  String s;
  s.reserve(reader.uid.size * 2);
  for (byte i = 0; i < reader.uid.size; i++) {
    byte b = reader.uid.uidByte[i];
    if (b < 0x10) s += '0';
    s += String(b, HEX);
  }
  s.toUpperCase();
  return s;
}

// ============================================================
//  getCardType()  —  PICC tipini okunabilir stringe çevir
// ============================================================
String getCardType(MFRC522::PICC_Type piccType) {
  switch (piccType) {
    case MFRC522::PICC_TYPE_MIFARE_MINI:    return "MIFARE Mini";
    case MFRC522::PICC_TYPE_MIFARE_1K:      return "MIFARE 1KB";
    case MFRC522::PICC_TYPE_MIFARE_4K:      return "MIFARE 4KB";
    case MFRC522::PICC_TYPE_MIFARE_UL:      return "MIFARE Ultralight";
    case MFRC522::PICC_TYPE_MIFARE_PLUS:    return "MIFARE Plus";
    case MFRC522::PICC_TYPE_MIFARE_DESFIRE: return "MIFARE DESFire";
    case MFRC522::PICC_TYPE_TNP3XXX:        return "TNP3XXX";
    case MFRC522::PICC_TYPE_NOT_COMPLETE:   return "Incomplete";
    default:                                return "Bilinmeyen";
  }
}

// ============================================================
//  haltRFID()  —  Kart oturumunu kapat (çift okuma önle)
// ============================================================
void haltRFID() {
  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
}

// ============================================================
//  rfidHealthy()  —  VersionReg'i okuyarak modülü doğrula
// ============================================================
bool rfidHealthy() {
  byte ver = rfid.PCD_ReadRegister(rfid.VersionReg);
  return (ver != 0x00 && ver != 0xFF);
}

// ============================================================
//  rfidEnsureHealthy()  —  Periyodik sağlık kontrolü ve kurtarma
//
//  İki senaryo yönetilir:
//  1. Açılışta chip hazır değildi (rfidInitOk=false): chip şimdi
//     cevap veriyorsa tam PCD_Init uygulanır.
//  2. Chip SPI hattında cevap vermiyor (0x00/0xFF): reinit dene.
// ============================================================
void rfidEnsureHealthy() {
  byte ver = rfid.PCD_ReadRegister(rfid.VersionReg);
  bool nowResponding = (ver != 0x00 && ver != 0xFF);

  if (!nowResponding) {
    // Chip gerçekten cevap vermiyor — yeniden başlat
    Serial.printf("[RFID] Saglik: 0x%02X — yanit yok, yeniden baslatiliyor...\n", ver);
    rfid.PCD_Init();
    delay(100);
    rfid.PCD_AntennaOn();
    rfid.PCD_SetAntennaGain(rfid.RxGain_max);
    byte ver2 = rfid.PCD_ReadRegister(rfid.VersionReg);
    rfidInitOk = (ver2 != 0x00 && ver2 != 0xFF);
    Serial.printf("[RFID] Yeniden baslatma sonucu: 0x%02X (%s)\n",
                  ver2, rfidInitOk ? "OK" : "BASARISIZ");
    return;
  }

  if (!rfidInitOk) {
    // Chip açılışta hazır değildi, şimdi hazır — tam konfigürasyon yükle
    Serial.printf("[RFID] Gec baslatma: 0x%02X alindi, PCD_Init uygulanıyor...\n", ver);
    rfid.PCD_Init();
    delay(100);
    rfid.PCD_AntennaOn();
    rfid.PCD_SetAntennaGain(rfid.RxGain_max);
    rfidInitOk = true;
    Serial.println("[RFID] Gec baslatma tamamlandi — kart okuma aktif");
  }
}
