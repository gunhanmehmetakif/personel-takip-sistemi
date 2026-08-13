// ============================================================
//  rfid.cpp  —  PN532 NFC Okuyucu Modülü Implementasyonu
// ============================================================
#include "rfid.h"

static unsigned long s_sonTarama = 0;
static unsigned long s_sonSaglik = 0;

// ============================================================
//  formatUID()  —  Byte dizisini "CE6D7900" formatına çevir
//
//  KRİTİK: AYRAÇSIZ ve BÜYÜK HARF. PC uygulamasındaki personel tablosu
//  ve tüm geçmiş kayıtlar bu formatta; ayraçlı ("CE:6D:79:00") yazılırsa
//  hiçbir kart tanınmaz. v3'teki MFRC522 sürümüyle birebir aynı çıktı.
// ============================================================
static String formatUID(const uint8_t* uid, uint8_t len) {
  String s;
  s.reserve(len * 2);
  for (uint8_t i = 0; i < len; i++) {
    if (uid[i] < 0x10) s += '0';
    s += String(uid[i], HEX);
  }
  s.toUpperCase();
  return s;
}

// ============================================================
//  initNFC()  —  I2C + PN532 başlat (setup'ta bir kez)
// ============================================================
bool initNFC() {
  nfc.begin();   // Wire.begin() + RESET darbesi bu çağrının içindedir

  uint32_t ver = nfc.getFirmwareVersion();
  if (!ver) {
    nfcOk = false;
    Serial.println("[NFC] PN532 bulunamadi! (kablolama / I2C adresi)");
    return false;
  }

  Serial.printf("[NFC] PN5%02X hazir — firmware %d.%d\n",
                (unsigned)((ver >> 24) & 0xFF),
                (int)((ver >> 16) & 0xFF), (int)((ver >> 8) & 0xFF));

  nfc.SAMConfig();   // normal okuyucu moduna al
  nfcOk = true;
  return true;
}

// ============================================================
//  nfcReadUID()  —  Kart tara (NFC_READ_TIMEOUT kadar bloklar)
// ============================================================
bool nfcReadUID(String &uidOut) {
  if (!nfcOk) return false;

  const unsigned long now = millis();
  if (now - s_sonTarama < NFC_POLL_MS) return false;
  s_sonTarama = now;

  uint8_t uid[7] = {0};
  uint8_t len    = 0;
  if (!nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &len, NFC_READ_TIMEOUT)) return false;
  if (len == 0) return false;

  const String s = formatUID(uid, len);

  // Çift okuma önleme. Kart okuyucunun üstünde durduğu sürece her
  // taramada pencere ilerletilir; yani bekleyen bir kart CARD_REPEAT_MS
  // sonra ikinci kez kaydedilmez — kartın kaldırılması gerekir.
  if (s == lastCardUID && (now - lastReadTime) < CARD_REPEAT_MS) {
    lastReadTime = now;
    return false;
  }

  lastCardUID  = s;
  lastReadTime = now;
  uidOut       = s;
  return true;
}

// ============================================================
//  nfcHealthTick()  —  Periyodik sağlık kontrolü ve kurtarma
//
//  Modül cevap vermiyorsa getFirmwareVersion() zaman aşımına kadar
//  (~1 sn) ve kurtarma denemesindeki begin() de (~0.5 sn) bloklar.
//  Bu yüzden aralık NFC_HEALTH_MS = 10 sn: arıza sırasında yeşil uyarı
//  deseni 10 saniyede bir kısa süre duraksar, sağlıklı durumda ise
//  kontrol milisaniyeler sürer.
// ============================================================
void nfcHealthTick() {
  const unsigned long now = millis();
  if (now - s_sonSaglik < NFC_HEALTH_MS) return;
  s_sonSaglik = now;

  if (nfc.getFirmwareVersion()) {
    if (!nfcOk) {
      Serial.println("[NFC] Modul tekrar cevap veriyor — yapilandiriliyor");
      nfc.SAMConfig();
      nfcOk = true;
    }
    return;
  }

  if (nfcOk) Serial.println("[NFC] Cevap yok — yeniden baslatiliyor...");
  nfcOk = false;

  nfc.begin();
  if (nfc.getFirmwareVersion()) {
    nfc.SAMConfig();
    nfcOk = true;
    Serial.println("[NFC] Kurtarma basarili — kart okuma aktif");
  } else {
    Serial.println("[NFC] Kurtarma basarisiz — kablolamayi kontrol edin");
  }
}
