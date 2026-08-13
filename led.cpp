// ============================================================
//  led.cpp  —  Bloklamayan LED Desen Motoru Implementasyonu
// ============================================================
#include "led.h"
#include "config.h"

static const LedDeseni* s_ambient  = nullptr;   // arka plan deseni
static const LedDeseni* s_event    = nullptr;   // çalan olay deseni (yoksa nullptr)
static const LedDeseni* s_aktif    = nullptr;   // şu an ilerletilen desen
static uint8_t          s_adim     = 0;
static unsigned long    s_adimBasi = 0;

// ============================================================
//  ledYaz()  —  Maskeyi pinlere uygula
// ============================================================
static void ledYaz(uint8_t mask) {
  digitalWrite(LED_RED_PIN,   (mask & LED_M_KIRMIZI) ? HIGH : LOW);
  digitalWrite(LED_GREEN_PIN, (mask & LED_M_YESIL)   ? HIGH : LOW);
}

// ============================================================
//  deseniBaslat()  —  Deseni baştan al (nullptr = LED'leri söndür)
// ============================================================
static void deseniBaslat(const LedDeseni* d) {
  if (d && d->sayi == 0) d = nullptr;   // boş desen = desen yok
  s_aktif    = d;
  s_adim     = 0;
  s_adimBasi = millis();
  ledYaz(d ? d->adimlar[0].mask : LED_M_YOK);
}

void ledInit() {
  pinMode(LED_RED_PIN,   OUTPUT);
  pinMode(LED_GREEN_PIN, OUTPUT);
  ledYaz(LED_M_YOK);
}

void ledSetAmbient(const LedDeseni* d) {
  s_ambient = d;
  if (s_event) return;      // olay çalıyor — bitince yeni ambient'e geçilecek
  deseniBaslat(d);
}

void ledPlayEvent(const LedDeseni* d) {
  s_event = d;
  deseniBaslat(d);
  if (!s_aktif) {           // boş/geçersiz olay deseni verildi
    s_event = nullptr;
    deseniBaslat(s_ambient);
  }
}

bool ledEventBusy() { return s_event != nullptr; }

// ============================================================
//  ledTick()  —  loop'tan çağrılır; adım süresi dolduysa ilerlet
// ============================================================
void ledTick() {
  if (!s_aktif) return;     // desen yok → LED'ler kapalı kalır

  const unsigned long now = millis();
  if (now - s_adimBasi < s_aktif->adimlar[s_adim].ms) return;

  s_adimBasi = now;
  s_adim++;

  if (s_adim >= s_aktif->sayi) {
    if (s_aktif->tekrar) {
      s_adim = 0;           // ambient → başa sar
    } else {
      s_event = nullptr;    // olay bitti → ambient'e dön
      deseniBaslat(s_ambient);
      return;
    }
  }

  ledYaz(s_aktif->adimlar[s_adim].mask);
}
