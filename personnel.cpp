// ============================================================
//  personnel.cpp  —  Personel Eşleme Modülü Implementasyonu
// ============================================================
#include "personnel.h"

// ---- Yerel yardımcı: baş/son boşlukları temizle ----
static String trimBoth(const String &s) {
  int start = 0;
  while (start < (int)s.length() && isspace((unsigned char)s[start])) start++;
  int end = (int)s.length() - 1;
  while (end >= start && isspace((unsigned char)s[end])) end--;
  if (end < start) return String("");
  return s.substring(start, end + 1);
}

// ============================================================
//  findPersonByUID()  —  Personeller.txt içinde UID'ye göre ara
//  SD sürekli mount kaldığından tek geçişte hem personel hem
//  silindi kontrolü yapılır; sdBegin/End çağrısı gerekmez.
// ============================================================
Person findPersonByUID(const String &uid) {
  if (!sdCardAvailable) { Person res; res.ok = false; res.deleted = false; return res; }
  // SD zaten mount — Raw versiyonu doğrudan kullan
  return findPersonByUIDRaw(uid);
}

// ============================================================
//  isUIDDeleted()  —  UID Silindi.txt'te var mı?
//  SD sürekli mount kaldığından sdBegin/End gerekmez.
// ============================================================
bool isUIDDeleted(const String &uid) {
  if (!sdCardAvailable) return false;
  return isUIDDeletedRaw(uid);
}

// ============================================================
//  isUIDDeletedRaw()  —  SD zaten açıkken Silindi.txt kontrolü
// ============================================================
bool isUIDDeletedRaw(const String &uid) {
  File f = SD.open("/Silindi.txt", FILE_READ);
  if (!f) return false;
  bool found = false;
  while (f.available()) {
    String line = f.readStringUntil('\n');
    line.replace("\r", ""); line.trim();
    String lineU = line; lineU.toUpperCase();
    String uidU  = uid;  uidU.toUpperCase();
    if (lineU == uidU) { found = true; break; }
  }
  f.close();
  return found;
}

// ============================================================
//  findPersonByUIDRaw()  —  SD zaten açıkken Personeller.txt okuma
// ============================================================
Person findPersonByUIDRaw(const String &uid) {
  Person res; res.ok = false; res.deleted = false;

  File f = SD.open("/Personeller.txt", FILE_READ);
  if (!f) return res;

  while (f.available()) {
    String line = f.readStringUntil('\n');
    line.replace("\r", "");
    if (line.length() == 0) continue;

    String lower = line; lower.toLowerCase();
    if (lower.startsWith("id,")) continue;

    int c1 = line.indexOf(',');
    int c2 = line.indexOf(',', c1 + 1);
    if (c1 < 0) continue;

    String id = trimBoth(line.substring(0, c1));
    String name, birth;
    if (c2 > c1) {
      name  = trimBoth(line.substring(c1 + 1, c2));
      birth = trimBoth(line.substring(c2 + 1));
    } else {
      name  = trimBoth(line.substring(c1 + 1));
      birth = "";
    }

    if (id == uid) {
      res.ok    = true;
      res.id    = id;
      res.name  = name;
      res.birth = birth;
      break;
    }
  }
  f.close();

  if (res.ok) res.deleted = isUIDDeletedRaw(uid);
  return res;
}

// ============================================================
//  turkishToAscii()  —  UTF-8 Türkçe karakterleri ASCII'ye çevir
//  (TFT_eSPI standart fontlar Türkçe harf içermez)
// ============================================================
String turkishToAscii(const String &in) {
  String out;
  out.reserve(in.length());

  for (int i = 0; i < (int)in.length(); ) {
    unsigned char c = in[i];

    // ASCII aralığı
    if (c < 0x80) { out += (char)c; i++; continue; }

    // İki baytlı UTF-8 sekansları
    if (i + 1 < (int)in.length()) {
      unsigned char c2 = in[i + 1];
      if      (c == 0xC3 && c2 == 0x87) { out += 'C'; i += 2; continue; }  // Ç
      else if (c == 0xC3 && c2 == 0xA7) { out += 'c'; i += 2; continue; }  // ç
      else if (c == 0xC3 && c2 == 0x96) { out += 'O'; i += 2; continue; }  // Ö
      else if (c == 0xC3 && c2 == 0xB6) { out += 'o'; i += 2; continue; }  // ö
      else if (c == 0xC3 && c2 == 0x9C) { out += 'U'; i += 2; continue; }  // Ü
      else if (c == 0xC3 && c2 == 0xBC) { out += 'u'; i += 2; continue; }  // ü
      else if (c == 0xC4 && c2 == 0x9E) { out += 'G'; i += 2; continue; }  // Ğ
      else if (c == 0xC4 && c2 == 0x9F) { out += 'g'; i += 2; continue; }  // ğ
      else if (c == 0xC4 && c2 == 0xB0) { out += 'I'; i += 2; continue; }  // İ
      else if (c == 0xC4 && c2 == 0xB1) { out += 'i'; i += 2; continue; }  // ı
      else if (c == 0xC5 && c2 == 0x9E) { out += 'S'; i += 2; continue; }  // Ş
      else if (c == 0xC5 && c2 == 0x9F) { out += 's'; i += 2; continue; }  // ş
    }

    // Bilinmeyen çok baytlı karakter — boşlukla değiştir
    out += ' ';
    i++;
  }
  return out;
}
