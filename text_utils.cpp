// ============================================================
//  text_utils.cpp  —  Metin Yardımcıları Implementasyonu
// ============================================================
#include "text_utils.h"

// ============================================================
//  turkishToAscii()  —  UTF-8 Türkçe karakterleri ASCII'ye çevir
//  (bazı seri monitörler UTF-8'i bozuk gösterir; isim loglarında kullanılır)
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
