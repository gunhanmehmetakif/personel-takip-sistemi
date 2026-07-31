// ============================================================
//  sd_tani.ino  —  SD Kart Tanı ve Onarım Aracı
//
//  KULLANIM:
//    1. Bu dosyayı Arduino IDE'de ayrı bir proje olarak aç
//    2. ESP32'ye yükle
//    3. Serial Monitor'ü aç (115200 baud)
//    4. Komutları gir (aşağıya bak)
//
//  KOMUTLAR (Serial Monitor'den):
//    d  → Dizin listesi (tüm dosyalar)
//    s  → Kart bilgisi (tip, boyut, boş alan)
//    c  → Kritik dosyaları kontrol et
//    r  → Klasör yapısını onar (/kayitlar, /kayitlar/meta)
//    t  → Test dosyası yaz / oku / sil
//    x  → Personeller.txt içeriğini göster
//    ?  → Komut listesi
//
//  İŞ BİTİNCE:
//    Ana projeyi (lcd.ino) tekrar yükle.
// ============================================================

#include <SPI.h>
#include <SD.h>

#define SD_CS_PIN    13   // config.h ile aynı
#define RFID_SS_PIN  21   // MFRC522 CS — SPI paylaşımı için devre dışı edilmeli
#define RFID_RST_PIN 22

// ESP32 VSPI varsayılan SPI pinleri
#define SPI_SCK  18
#define SPI_MISO 19
#define SPI_MOSI 23

// ── Yardımcı: dizini özyinelemeli listele ──────────────────
void listDir(File dir, int indent) {
  while (true) {
    File entry = dir.openNextFile();
    if (!entry) break;
    for (int i = 0; i < indent; i++) Serial.print("  ");
    Serial.print(entry.isDirectory() ? "[D] " : "[F] ");
    Serial.print(entry.name());
    if (!entry.isDirectory()) {
      Serial.print("  (");
      Serial.print(entry.size());
      Serial.print(" B)");
    }
    Serial.println();
    if (entry.isDirectory()) listDir(entry, indent + 1);
    entry.close();
  }
}

// ── Kart tipini string'e çevir (ESP32 SD kütüphanesi sabitleri) ────────────
const char* cardTypeStr(sdcard_type_t t) {
  switch (t) {
    case CARD_MMC:     return "MMC";
    case CARD_SD:      return "SD";
    case CARD_SDHC:    return "SDHC/SDXC";
    case CARD_NONE:    return "Kart yok";
    default:           return "Bilinmiyor";
  }
}

bool sdOK = false;

// ── Tüm CS pinlerini HIGH yap (SPI çakışmasını önle) ──────
void deselektAllCS() {
  // SD CS
  pinMode(SD_CS_PIN, OUTPUT);
  digitalWrite(SD_CS_PIN, HIGH);
  // RFID CS — bu sketChte RFID init yok ama pin yüzen kalmasın
  pinMode(RFID_SS_PIN, OUTPUT);
  digitalWrite(RFID_SS_PIN, HIGH);
  // RFID RESET — aktif LOW, HIGH'da tut
  pinMode(RFID_RST_PIN, OUTPUT);
  digitalWrite(RFID_RST_PIN, HIGH);
  delay(50);
}

// ── SD başlat (farklı hızlarda dene) ──────────────────────
bool initSD() {
  Serial.println("\n[SD] Baslatiliyor...");
  Serial.println("     SCK=" + String(SPI_SCK) +
                 " MISO=" + String(SPI_MISO) +
                 " MOSI=" + String(SPI_MOSI) +
                 " CS=" + String(SD_CS_PIN));

  // RFID ve SD CS pinlerini devre dışı et
  deselektAllCS();

  // SPI'yi açık pin tanımıyla başlat
  SPI.end();
  delay(100);
  SPI.begin(SPI_SCK, SPI_MISO, SPI_MOSI, SD_CS_PIN);
  delay(100);

  uint32_t speeds[] = {4000000, 2000000, 1000000, 400000};
  const char* labels[] = {"4 MHz", "2 MHz", "1 MHz", "400 kHz"};
  for (int i = 0; i < 4; i++) {
    SD.end();
    delay(150);
    if (SD.begin(SD_CS_PIN, SPI, speeds[i])) {
      Serial.println("[SD] OK @ " + String(labels[i]));
      return true;
    }
    Serial.println("[SD] BASARISIZ @ " + String(labels[i]));
    delay(200);
  }
  Serial.println("[SD] HATA: Kart algilanamadi!");
  Serial.println("  Olasiliklar:");
  Serial.println("  1) Kart yuvasinda degil / gevrek");
  Serial.println("  2) Kart bozuk (baska kart deneyin)");
  Serial.println("  3) SPI pinleri farkli (SCK/MISO/MOSI'yi kontrol edin)");
  Serial.println("  4) CS pini yanlis (mevcut: " + String(SD_CS_PIN) + ")");
  return false;
}

// ── Komut: kart bilgisi ────────────────────────────────────
void cmdKartBilgisi() {
  uint64_t boyut = SD.cardSize() / (1024 * 1024);
  uint64_t toplam = SD.totalBytes() / (1024 * 1024);
  uint64_t kullanilan = SD.usedBytes() / (1024 * 1024);

  Serial.println("\n===== KART BİLGİSİ =====");
  Serial.println("Tip       : " + String(cardTypeStr(SD.cardType())));
  Serial.println("Ham boyut : " + String((unsigned long)boyut) + " MB");
  Serial.println("Toplam    : " + String((unsigned long)toplam) + " MB");
  Serial.println("Kullanilan: " + String((unsigned long)kullanilan) + " MB");
  Serial.println("Bos       : " + String((unsigned long)(toplam - kullanilan)) + " MB");
  Serial.println("========================");
}

// ── Komut: dizin listesi ───────────────────────────────────
void cmdDizin() {
  Serial.println("\n===== DOSYA LİSTESİ =====");
  File root = SD.open("/");
  if (!root) { Serial.println("Kok dizin acilamadi!"); return; }
  listDir(root, 0);
  root.close();
  Serial.println("=========================");
}

// ── Komut: kritik dosya kontrolü ──────────────────────────
void cmdKontrol() {
  Serial.println("\n===== KRİTİK DOSYA KONTROLÜ =====");

  const char* dosyalar[] = {
    "/Personeller.txt",
    "/Silindi.txt"
  };
  const char* klasorler[] = {
    "/kayitlar",
    "/kayitlar/meta"
  };

  for (const char* k : klasorler) {
    bool var = SD.exists(k);
    Serial.print(var ? "[OK]  " : "[YOK] ");
    Serial.println(k);
  }
  for (const char* d : dosyalar) {
    bool var = SD.exists(d);
    Serial.print(var ? "[OK]  " : "[YOK] ");
    Serial.print(d);
    if (var) {
      File f = SD.open(d, FILE_READ);
      if (f) { Serial.print("  (" + String(f.size()) + " B)"); f.close(); }
    }
    Serial.println();
  }
  Serial.println("==================================");
}

// ── Komut: yapıyı onar ────────────────────────────────────
void cmdOnar() {
  Serial.println("\n===== ONARIM BAŞLIYOR =====");
  bool hata = false;

  // /kayitlar/
  if (!SD.exists("/kayitlar")) {
    Serial.print("/kayitlar klasoru olusturuluyor... ");
    if (SD.mkdir("/kayitlar")) Serial.println("OK");
    else { Serial.println("HATA"); hata = true; }
  } else {
    Serial.println("/kayitlar zaten var.");
  }

  // /kayitlar/meta/
  if (!SD.exists("/kayitlar/meta")) {
    Serial.print("/kayitlar/meta klasoru olusturuluyor... ");
    if (SD.mkdir("/kayitlar/meta")) Serial.println("OK");
    else { Serial.println("HATA"); hata = true; }
  } else {
    Serial.println("/kayitlar/meta zaten var.");
  }

  // /Personeller.txt — sadece yoksa oluştur (üzerine YAZMA!)
  if (!SD.exists("/Personeller.txt")) {
    Serial.print("/Personeller.txt olusturuluyor... ");
    File f = SD.open("/Personeller.txt", FILE_WRITE);
    if (f) { f.println("ID,Ad Soyad,Dogum Tarihi"); f.close(); Serial.println("OK"); }
    else { Serial.println("HATA"); hata = true; }
  } else {
    Serial.println("/Personeller.txt zaten var — dokunulmadi.");
  }

  // /Silindi.txt — sadece yoksa oluştur
  if (!SD.exists("/Silindi.txt")) {
    Serial.print("/Silindi.txt olusturuluyor... ");
    File f = SD.open("/Silindi.txt", FILE_WRITE);
    if (f) { f.close(); Serial.println("OK"); }
    else { Serial.println("HATA"); hata = true; }
  } else {
    Serial.println("/Silindi.txt zaten var — dokunulmadi.");
  }

  if (hata) {
    Serial.println("\n[!] Bazi islemler basarisiz oldu.");
    Serial.println("    SD kart fiziksel olarak hasarli olabilir.");
    Serial.println("    Karti degistirmeniz gerekebilir.");
  } else {
    Serial.println("\n[OK] Onarim tamamlandi.");
    Serial.println("     Simdi ana firmware'i (lcd.ino) tekrar yukleyebilirsiniz.");
  }
  Serial.println("===========================");
}

// ── Komut: test dosyası yaz/oku/sil ──────────────────────
void cmdTest() {
  Serial.println("\n===== YAZMA / OKUMA TESTİ =====");
  const char* yol = "/sd_test_dosyasi.tmp";

  // Yaz
  Serial.print("Yazma testi... ");
  File f = SD.open(yol, FILE_WRITE);
  if (!f) { Serial.println("HATA — dosya acilamadi"); return; }
  f.println("test1234567890");
  f.flush();
  f.close();
  Serial.println("OK");

  // Oku
  Serial.print("Okuma testi... ");
  f = SD.open(yol, FILE_READ);
  if (!f) { Serial.println("HATA — dosya acilamadi"); return; }
  String icerik = f.readStringUntil('\n');
  f.close();
  if (icerik.startsWith("test1234567890")) Serial.println("OK  icerik: \"" + icerik + "\"");
  else Serial.println("HATA — okunan: \"" + icerik + "\"");

  // Sil
  Serial.print("Silme testi... ");
  if (SD.remove(yol)) Serial.println("OK");
  else Serial.println("HATA");

  Serial.println("================================");
}

// ── Komut: Personeller.txt içeriğini göster ───────────────
void cmdPersoneller() {
  Serial.println("\n===== PERSONELLER.TXT =====");
  File f = SD.open("/Personeller.txt", FILE_READ);
  if (!f) { Serial.println("Dosya acilamadi!"); return; }
  int satir = 0;
  while (f.available()) {
    String line = f.readStringUntil('\n');
    line.trim();
    if (line.length() == 0) continue;
    Serial.println(String(++satir) + ": " + line);
  }
  f.close();
  if (satir == 0) Serial.println("(dosya bos)");
  Serial.println("===========================");
}

// ── Yardım ────────────────────────────────────────────────
void cmdYardim() {
  Serial.println("\n===== KOMUTLAR =====");
  Serial.println("  d → Dizin listesi");
  Serial.println("  s → Kart bilgisi");
  Serial.println("  c → Kritik dosya kontrolu");
  Serial.println("  r → Klasor yapısını onar");
  Serial.println("  t → Yazma/okuma testi");
  Serial.println("  x → Personeller.txt goster");
  Serial.println("  ? → Bu yardim");
  Serial.println("====================");
}

// ══════════════════════════════════════════════════════════
void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n========================================");
  Serial.println("  SD KART TANI & ONARIM ARACI");
  Serial.println("  CS Pin: " + String(SD_CS_PIN));
  Serial.println("========================================");

  sdOK = initSD();

  if (sdOK) {
    cmdKartBilgisi();
    cmdKontrol();
  }

  cmdYardim();
  Serial.print("\n> ");
}

void loop() {
  if (!Serial.available()) return;

  char cmd = Serial.read();
  // Satır sonu karakterlerini yut
  while (Serial.available() && (Serial.peek() == '\r' || Serial.peek() == '\n'))
    Serial.read();

  if (cmd == '\r' || cmd == '\n') { Serial.print("> "); return; }

  Serial.println(cmd);  // echo

  if (!sdOK && cmd != '?') {
    Serial.println("SD kart hazir degil! Once karti kontrol edin.");
    // Yeniden deneme
    sdOK = initSD();
    Serial.print("> ");
    return;
  }

  switch (cmd) {
    case 'd': cmdDizin();       break;
    case 's': cmdKartBilgisi(); break;
    case 'c': cmdKontrol();     break;
    case 'r': cmdOnar();        break;
    case 't': cmdTest();        break;
    case 'x': cmdPersoneller(); break;
    case '?': cmdYardim();      break;
    default:
      Serial.println("Bilinmeyen komut. '?' yazin.");
  }

  Serial.print("\n> ");
}
