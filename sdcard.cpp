// ============================================================
//  sdcard.cpp  —  SD Kart Modülü Implementasyonu
//
//  MİMARİ: RC522 ve SD kart aynı SPI hattını paylaşıyor.
//  Her iki kütüphane de kendi SPI transaction'larını (begin/end)
//  ve CS pinini yönetiyor; dolayısıyla ikisi birlikte, hiç
//  power-cycle edilmeden, aynı hatta yaşayabilir.
//
//  initSD()      → setup'ta bir kez çağrılır, SD mount kalır
//  sdBeginForSPI → geriye uyumluluk: sadece mount durumu döner
//  sdEndForSPI   → geriye uyumluluk: no-op
// ============================================================
#include "sdcard.h"

// ============================================================
//  initSD()  —  SD'yi bir kez mount et (setup içinde çağrılır)
// ============================================================
bool initSD() {
  // Önce normal hızda dene
  if (SD.begin(SD_CS_PIN, SPI, SD_SPI_HZ)) {
    Serial.println("   SD OK (normal hiz, CS=" + String(SD_CS_PIN) + ")");
    return ensureSDStructure();
  }

  // Başarısız → güvenli düşük hızda tekrar dene
  Serial.println("   SD: normal hiz basarisiz, dusuk hiz deneniyor...");
  delay(100);
  SD.end();
  delay(50);
  if (SD.begin(SD_CS_PIN, SPI, SD_SPI_HZ_SAFE)) {
    Serial.println("   SD OK (dusuk hiz, CS=" + String(SD_CS_PIN) + ")");
    return ensureSDStructure();
  }

  Serial.println("   SD HATA (CS=" + String(SD_CS_PIN) + ")");
  return false;
}

// ============================================================
//  sdBeginForSPI()  —  Geriye uyumluluk wrapper
//  RC522'ye dokunmaz; SD mount ise true döner.
// ============================================================
bool sdBeginForSPI() {
  return sdCardAvailable;
}

// ============================================================
//  sdEndForSPI()  —  Geriye uyumluluk wrapper (no-op)
//  RC522'ye dokunmaz; SD sürekli mount kalır.
// ============================================================
void sdEndForSPI() {
  // Kasıtlı olarak boş — power-cycle mimarisi kaldırıldı.
}

// ============================================================
//  ensureLogsFolder()  —  /kayitlar/ klasörünü oluştur
// ============================================================
bool ensureLogsFolder() {
  if (!SD.exists("/kayitlar")) return SD.mkdir("/kayitlar");
  return true;
}

// ============================================================
//  ensureSDStructure()  —  Gerekli klasör ve dosyaları oluştur
// ============================================================
bool ensureSDStructure() {
  if (!ensureLogsFolder()) return false;

  // Manuel düzenlemelerin meta verisi için klasör
  if (!SD.exists("/kayitlar/meta")) SD.mkdir("/kayitlar/meta");

  if (!SD.exists("/Personeller.txt")) {
    File f = SD.open("/Personeller.txt", FILE_WRITE);
    if (!f) return false;
    f.println("ID,Ad Soyad,Dogum Tarihi");
    f.close();
  }
  return true;
}

// ============================================================
//  appendAttendanceLine()  —  Günlük kayıt dosyasına satır ekle
// ============================================================
bool appendAttendanceLine(const String &uid, const tm &ti) {
  char dateBuf[11];
  char timeBuf[9];
  snprintf(dateBuf, sizeof(dateBuf), "%04d-%02d-%02d", ti.tm_year + 1900, ti.tm_mon + 1, ti.tm_mday);
  snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d:%02d", ti.tm_hour, ti.tm_min, ti.tm_sec);

  String path = String("/kayitlar/") + dateBuf + ".txt";
  File f = SD.open(path, FILE_APPEND);
  if (!f) f = SD.open(path, FILE_WRITE);
  if (!f) return false;

  String line = uid + "," + dateBuf + " " + timeBuf + "\n";
  size_t n = f.print(line);
  f.flush();
  f.close();
  return (n == line.length());
}

// ============================================================
//  countUIDToday()  —  Bugünkü dosyada UID kaç kez var?
// ============================================================
int countUIDToday(const String &uid, const tm &ti) {
  char dateBuf[11];
  snprintf(dateBuf, sizeof(dateBuf), "%04d-%02d-%02d", ti.tm_year + 1900, ti.tm_mon + 1, ti.tm_mday);
  String path = String("/kayitlar/") + dateBuf + ".txt";

  File f = SD.open(path, FILE_READ);
  if (!f) return 0;

  int cnt = 0;
  String prefix = uid + ",";
  while (f.available()) {
    String line = f.readStringUntil('\n');
    if (line.startsWith(prefix)) cnt++;
  }
  f.close();
  return cnt;
}
