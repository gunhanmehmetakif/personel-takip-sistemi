// ============================================================
//  rc522_test.ino  —  RC522 TANI sketch'i (v4 — duzeltilmis tarama)
//
//  ONCEKI BULGULAR:
//   1. Paylasilan SPI hattinda TFT(CS=15) ve SD(CS=13) pinleri
//      bosta kaliyordu -> RC522 okumalari bozuluyordu.
//      Bu pinleri HIGH'a cekince Ver:0x92 tamamen stabil oldu.
//   2. v2 testinde kart TAM okundu (UID 049D97CF, MIFARE 1KB),
//      yani donanim kart okuyabiliyor.
//
//  v3'TEKI TEST HATASI (bu surumde duzeltildi):
//   PICC_RequestA (REQA) sadece IDLE durumdaki karti uyandirir.
//   Bir kart ATQA verip UID okumasi yarida kalirsa READY durumunda
//   takili kalir ve sonraki TUM REQA'lara cevap vermez. v3'te bu
//   yuzden ilk kazanc satirlarindan sonra her sey 0 cikti; bu
//   "yuksek kazanc kotu" anlamina GELMIYOR, olcum bozulmustu.
//
//   COZUM: her denemeden ONCE anteni kisa sure kapatip acmak.
//   Alan kesilince kart elektriksel olarak sifirlanip IDLE'a doner.
//
//  Karti okuyucunun UZERINE koyup SABIT tutun.
//
//  Pinler: RFID RST=22 SS=21 | SPI SCK=18 MISO=19 MOSI=23
//          TFT CS=15 | SD CS=13  (ikisi de HIGH'a cekilir)
// ============================================================
#include <SPI.h>
#include <MFRC522.h>

#define RST_PIN     22
#define SS_PIN      21
#define TFT_CS_PIN  15
#define SD_CS_PIN   13

MFRC522 rfid(SS_PIN, RST_PIN);

struct GainLevel { byte value; const char* label; };
const GainLevel GAINS[] = {
  { 0x00, "18 dB (min)" },
  { 0x10, "23 dB" },
  { 0x40, "33 dB (varsayilan)" },
  { 0x50, "38 dB" },
  { 0x60, "43 dB" },
  { 0x70, "48 dB (max)" },
};
const int GAIN_COUNT = sizeof(GAINS) / sizeof(GAINS[0]);

const int TRIES_PER_GAIN = 20;

// ------------------------------------------------------------
//  RF alanini kesip geri acar -> menzildeki kart IDLE'a doner.
//  v3'teki "kart kilitlenmesi" sorununun cozumu bu.
// ------------------------------------------------------------
void resetField() {
  rfid.PCD_AntennaOff();
  delay(15);
  rfid.PCD_AntennaOn();
  delay(15);
}

// ------------------------------------------------------------
//  Tek deneme.
//  0 = hic gorulmedi, 1 = gorildu ama UID okunamadi, 2 = tam basari
// ------------------------------------------------------------
int probeOnce() {
  resetField();

  rfid.PCD_WriteRegister(rfid.TxModeReg, 0x00);
  rfid.PCD_WriteRegister(rfid.RxModeReg, 0x00);
  rfid.PCD_WriteRegister(rfid.ModWidthReg, 0x26);

  byte atqa[2];
  byte size = sizeof(atqa);
  if (rfid.PICC_RequestA(atqa, &size) != MFRC522::STATUS_OK) return 0;

  int result = 1;
  if (rfid.PICC_ReadCardSerial()) result = 2;

  // Basarili da olsa olmasa da oturumu kapat — kart takili kalmasin
  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
  return result;
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n=== RC522 TANI v4 — DUZELTILMIS KAZANC TARAMASI ===");

  pinMode(TFT_CS_PIN, OUTPUT); digitalWrite(TFT_CS_PIN, HIGH);
  pinMode(SD_CS_PIN,  OUTPUT); digitalWrite(SD_CS_PIN,  HIGH);

  SPI.begin();
  rfid.PCD_Init();
  delay(100);

  byte ver = rfid.PCD_ReadRegister(rfid.VersionReg);
  Serial.print("Chip versiyonu: 0x"); Serial.println(ver, HEX);
  Serial.println("\n>>> KARTI OKUYUCUNUN UZERINE KOYUN VE SABIT TUTUN <<<");
  Serial.println(">>> Tarama 3 saniye sonra basliyor...\n");
  delay(3000);
}

void loop() {
  Serial.println("========== YENI TARAMA TURU ==========");
  Serial.println("Kazanc              | Gorulen | Tam okuma | Basari");
  Serial.println("--------------------+---------+-----------+-------");

  int bestScore = -1;
  const char* bestLabel = "-";
  byte bestValue = 0x40;

  for (int g = 0; g < GAIN_COUNT; g++) {
    rfid.PCD_SetAntennaGain(GAINS[g].value);
    delay(50);

    int seen = 0, full = 0;
    for (int i = 0; i < TRIES_PER_GAIN; i++) {
      int r = probeOnce();
      if (r >= 1) seen++;
      if (r == 2) full++;
      delay(25);
    }

    int pct = (full * 100) / TRIES_PER_GAIN;
    Serial.printf("%-19s | %2d/%-5d | %2d/%-8d | %%%d\n",
                  GAINS[g].label, seen, TRIES_PER_GAIN,
                  full, TRIES_PER_GAIN, pct);

    if (full > bestScore) {
      bestScore = full;
      bestLabel = GAINS[g].label;
      bestValue = GAINS[g].value;
    }
  }

  Serial.println("--------------------+---------+-----------+-------");
  Serial.printf(">>> EN IYI: %s (0x%02X) — %d/%d tam okuma\n\n",
                bestLabel, bestValue, bestScore, TRIES_PER_GAIN);

  if (bestScore == 0) {
    Serial.println("!!! Hicbir kazancta TAM okuma yok.");
    Serial.println("!!! Kart okuyucunun tam uzerinde mi? Besleme 3.3V saglam mi?");
  }

  Serial.println("(5 sn sonra tekrar)\n");
  delay(5000);
}
