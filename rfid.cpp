// ============================================================
//  rfid.cpp  —  RFID Modülü Implementasyonu
// ============================================================
#include "rfid.h"

// Açılışta PCD_Init başarılı oldu mu?
// false ise sağlık monitörü chip hazır olunca tam init uygular.
static bool rfidInitOk = false;

// ============================================================
//  isValidVersion()  —  VersionReg gercek bir chip surumu mu?
//
//  ÖNEMLİ: Eskiden "0x00 ve 0xFF değilse sağlıklı" deniyordu. Bu
//  yüzden SPI hattındaki gürültüden gelen 0x80 / 0x10 gibi anlamsız
//  değerler "OK" sayılıyor ve sistem kart okuyamazken "kart okuma
//  aktif" yazıyordu. Artık sadece BİLİNEN sürümler kabul edilir.
// ============================================================
static bool isValidVersion(byte ver) {
  return (ver == 0x91 || ver == 0x92 ||   // Gerçek MFRC522 v1.0 / v2.0
          ver == 0x88 ||                   // Fudan FM17522 klonu
          ver == 0x90 ||                   // Sürüm 0.0
          ver == 0xB2);                    // Bilinen varyant
}

// ============================================================
//  initRFID()  —  SPI + MFRC522 başlat (setup'ta bir kez)
// ============================================================
void initRFID() {
  rfid.PCD_Init();
  delay(100);
  // NOT: PCD_SetAntennaGain(RxGain_max) bilerek cagrilmiyor - bu
  // modulde SPI okumalarini kararsizlastirip rastgele/gecersiz
  // VersionReg degerlerine yol aciyordu. PCD_Init() zaten anteni
  // varsayilan kazancla acik birakir.

  byte ver = rfid.PCD_ReadRegister(rfid.VersionReg);
  rfidInitOk = isValidVersion(ver);

  Serial.printf("RFID Firmware: 0x%02X", ver);
  if      (ver == 0x91 || ver == 0x92) Serial.println(" (RC522 OK)");
  else if (isValidVersion(ver))        Serial.println(" (klon/varyant — OK)");
  else if (ver == 0x00 || ver == 0xFF) Serial.println(" (cevap yok — saglik monitoru devralacak)");
  else                                  Serial.println(" (GECERSIZ/GURULTU — SPI hatti sorunlu!)");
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
  return isValidVersion(rfid.PCD_ReadRegister(rfid.VersionReg));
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

  if (!isValidVersion(ver)) {
    // Chip cevap vermiyor VEYA hattan gurultu geliyor — yeniden başlat
    Serial.printf("[RFID] Saglik: 0x%02X — gecersiz, yeniden baslatiliyor...\n", ver);
    rfid.PCD_Init();
    delay(100);
    byte ver2 = rfid.PCD_ReadRegister(rfid.VersionReg);
    rfidInitOk = isValidVersion(ver2);
    Serial.printf("[RFID] Yeniden baslatma sonucu: 0x%02X (%s)\n",
                  ver2, rfidInitOk ? "OK" : "BASARISIZ");
    return;
  }

  if (!rfidInitOk) {
    // Chip açılışta hazır değildi, şimdi hazır — tam konfigürasyon yükle
    Serial.printf("[RFID] Gec baslatma: 0x%02X alindi, PCD_Init uygulanıyor...\n", ver);
    rfid.PCD_Init();
    delay(100);
    rfidInitOk = true;
    Serial.println("[RFID] Gec baslatma tamamlandi — kart okuma aktif");
  }
}
