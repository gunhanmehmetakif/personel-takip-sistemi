// ============================================================
//  status.cpp  —  Sistem Durumu ve Geri Bildirim Dili
// ============================================================
#include "status.h"
#include "led.h"
#include "audio.h"

// ============================================================
//  BEKLEME (AMBIENT) DESENLERİ
//
//  TASARIM KURALI: HER ARIZA KIRMIZIDIR. Yeşil yalnızca olumlu sonuç
//  demektir (giriş/çıkış kabul edildi, doğum günü) — bir hata sinyalinde
//  yeşilin görünmesi "başarılı" diye okunur ve kullanıcıyı yanıltır.
//  Bu yüzden üç arıza durumu da kırmızıdır ve yalnızca FLAŞ SAYISIYLA
//  ayrışır: 1 = WiFi yok, 2 = sunucu yok, 3 = başka sorun.
//
//  Sayının rahat sayılabilmesi için üç desende de flaş süresi (200 ms) ve
//  flaşlar arası boşluk (250 ms) AYNIDIR; grupları ayıran uzun boşluk
//  değişir ve toplam çevrim üçünde de tam 2000 ms'dir.
//
//  Bekleme desenleri SESSİZDİR; ses yalnızca olaylarda çıkar.
// ============================================================

// WiFi yok → kırmızı, 1 flaş
static const LedAdim ADIM_WIFI_YOK[] = {
  {LED_M_KIRMIZI, 200}, {LED_M_YOK, 1800}
};
static const LedDeseni DESEN_WIFI_YOK = {ADIM_WIFI_YOK, 2, true};

// Sunucu yok → kırmızı, 2 flaş
static const LedAdim ADIM_SUNUCU_YOK[] = {
  {LED_M_KIRMIZI, 200}, {LED_M_YOK, 250},
  {LED_M_KIRMIZI, 200}, {LED_M_YOK, 1350}
};
static const LedDeseni DESEN_SUNUCU_YOK = {ADIM_SUNUCU_YOK, 4, true};

// Sunucu OK ama başka sorun (saat yok / PN532 arızalı) → kırmızı, 3 flaş
static const LedAdim ADIM_UYARI[] = {
  {LED_M_KIRMIZI, 200}, {LED_M_YOK, 250},
  {LED_M_KIRMIZI, 200}, {LED_M_YOK, 250},
  {LED_M_KIRMIZI, 200}, {LED_M_YOK, 900}
};
static const LedDeseni DESEN_UYARI = {ADIM_UYARI, 6, true};

// DURUM_NORMAL için desen yok — ambient nullptr, iki LED de kapalı.

// Kurulum modu (captive portal açık) → kırmızı/yeşil DÖNÜŞÜMLÜ.
// Bilinçli olarak kuralın tek istisnası: bu bir arıza değil, "cihaz seni
// bekliyor" demektir. Hiçbir hata deseninde yeşil yanmadığı için renk
// dönüşümü başka hiçbir şeyle karıştırılamaz.
static const LedAdim ADIM_KURULUM[] = {
  {LED_M_KIRMIZI, 400}, {LED_M_YESIL, 400}
};
static const LedDeseni DESEN_KURULUM = {ADIM_KURULUM, 2, true};

// ============================================================
//  OLAY (EVENT) DESENLERİ
//
//  Aynı kural: hata = kırmızı, başarı = yeşil. Dört hata olayı kendi
//  aralarında RİTİMLE ayrışır (hızlı 4 / yavaş 2 / orta 3 / tek uzun);
//  ayrıca her birinin sesi de farklıdır.
//
//  Olay desenleri bekleme desenleriyle karışmaz: bekleme desenlerinde
//  her grubun sonunda ≥900 ms sessizlik vardır, olaylar ise kesintisiz
//  bir seri olarak akıp biter ve zaten kart okutmanın hemen ardından gelir.
// ============================================================
static const LedAdim ADIM_ACILIS[]     = {{LED_M_KIRMIZI, 200}, {LED_M_YESIL, 200}};
static const LedDeseni DESEN_ACILIS    = {ADIM_ACILIS, 2, false};

static const LedAdim ADIM_GIRIS[]      = {{LED_M_YESIL, 1200}};
static const LedDeseni DESEN_GIRIS     = {ADIM_GIRIS, 1, false};

static const LedAdim ADIM_CIKIS[]      = {{LED_M_YESIL, 200}, {LED_M_YOK, 150},
                                          {LED_M_YESIL, 200}, {LED_M_YOK, 150}};
static const LedDeseni DESEN_CIKIS     = {ADIM_CIKIS, 4, false};

static const LedAdim ADIM_DOGUMGUNU[]  = {{LED_M_YESIL, 120}, {LED_M_YOK, 120},
                                          {LED_M_YESIL, 120}, {LED_M_YOK, 120},
                                          {LED_M_YESIL, 120}, {LED_M_YOK, 120},
                                          {LED_M_YESIL, 120}, {LED_M_YOK, 120},
                                          {LED_M_YESIL, 120}, {LED_M_YOK, 120},
                                          {LED_M_YESIL, 120}, {LED_M_YOK, 120}};
static const LedDeseni DESEN_DOGUMGUNU = {ADIM_DOGUMGUNU, 12, false};

static const LedAdim ADIM_YETKISIZ[]   = {{LED_M_KIRMIZI, 120}, {LED_M_YOK, 120},
                                          {LED_M_KIRMIZI, 120}, {LED_M_YOK, 120},
                                          {LED_M_KIRMIZI, 120}, {LED_M_YOK, 120},
                                          {LED_M_KIRMIZI, 120}, {LED_M_YOK, 120}};
static const LedDeseni DESEN_YETKISIZ  = {ADIM_YETKISIZ, 8, false};

static const LedAdim ADIM_BILINMEYEN[] = {{LED_M_KIRMIZI, 400}, {LED_M_YOK, 200},
                                          {LED_M_KIRMIZI, 400}, {LED_M_YOK, 200}};
static const LedDeseni DESEN_BILINMEYEN = {ADIM_BILINMEYEN, 4, false};

static const LedAdim ADIM_SUNUCU_HATA[] = {{LED_M_KIRMIZI, 150}, {LED_M_YOK, 150},
                                           {LED_M_KIRMIZI, 150}, {LED_M_YOK, 150},
                                           {LED_M_KIRMIZI, 150}, {LED_M_YOK, 150}};
static const LedDeseni DESEN_SUNUCU_HATA = {ADIM_SUNUCU_HATA, 6, false};

// Saat yok → tek uzun kırmızı; diğer üç hata olayının hiçbirine benzemesin
static const LedAdim ADIM_SAAT_YOK[]   = {{LED_M_KIRMIZI, 900}, {LED_M_YOK, 150}};
static const LedDeseni DESEN_SAAT_YOK  = {ADIM_SAAT_YOK, 2, false};

// Fabrika ayarlarına dönüş onayı → İKİ LED birden 3 kez. Tek olayda iki
// LED'in birlikte yanması yalnızca burada olur; "sildim" demektir.
static const LedAdim ADIM_SIFIRLAMA[]  = {{LED_M_IKISI, 300}, {LED_M_YOK, 150},
                                          {LED_M_IKISI, 300}, {LED_M_YOK, 150},
                                          {LED_M_IKISI, 300}, {LED_M_YOK, 150}};
static const LedDeseni DESEN_SIFIRLAMA = {ADIM_SIFIRLAMA, 6, false};

// ============================================================
//  Durum makinesi
// ============================================================
static SysDurum s_durum      = DURUM_NORMAL;
static bool     s_baslatildi = false;

SysDurum hesaplaDurum() {
  if (WiFi.status() != WL_CONNECTED) return DURUM_WIFI_YOK;
  if (!serverAvailable)              return DURUM_SUNUCU_YOK;
  if (!timeReady || !nfcOk)          return DURUM_UYARI;
  return DURUM_NORMAL;
}

SysDurum aktifDurum() { return s_durum; }

const char* durumAdi(SysDurum d) {
  switch (d) {
    case DURUM_WIFI_YOK:    return "WiFi YOK (kirmizi 1 flas)";
    case DURUM_SUNUCU_YOK:  return "Sunucu YOK (kirmizi 2 flas)";
    case DURUM_UYARI:       return "Uyari - sunucu OK, baska sorun var (kirmizi 3 flas)";
    default:                return "Normal (LED'ler kapali)";
  }
}

// ============================================================
//  statusTick()  —  loop'tan çağrılır; durum değiştiyse deseni değiştir
//  Değişmediyse hiçbir şey yapmaz, deseni baştan sarmaz.
// ============================================================
void statusTick() {
  const SysDurum d = hesaplaDurum();
  if (s_baslatildi && d == s_durum) return;

  const bool ilkKurulum = !s_baslatildi;
  s_baslatildi = true;
  s_durum      = d;

  Serial.printf("[DURUM] %s\n", durumAdi(d));
  if (d == DURUM_UYARI) {
    Serial.printf("[DURUM] ayrinti: saat=%s  PN532=%s\n",
                  timeReady ? "OK" : "YOK", nfcOk ? "OK" : "YOK");
  }

  switch (d) {
    case DURUM_WIFI_YOK:   ledSetAmbient(&DESEN_WIFI_YOK);   break;
    case DURUM_SUNUCU_YOK: ledSetAmbient(&DESEN_SUNUCU_YOK); break;
    case DURUM_UYARI:      ledSetAmbient(&DESEN_UYARI);      break;
    default:               ledSetAmbient(nullptr);           break;   // LED'ler kapalı
  }

#if STATUS_CHANGE_BEEP
  if (!ilkKurulum) {
    if (d == DURUM_NORMAL) playDogruSesi();
    else                   playHataSesi();
  }
#endif
  (void)ilkKurulum;   // STATUS_CHANGE_BEEP kapalıyken kullanılmıyor
}

// ============================================================
//  Olay geri bildirimleri
// ============================================================
void geriBildirimAcilis()     { ledPlayEvent(&DESEN_ACILIS);       playAcilisSesi();  }
void geriBildirimGiris()      { ledPlayEvent(&DESEN_GIRIS);        playDogruSesi();   }
void geriBildirimCikis()      { ledPlayEvent(&DESEN_CIKIS);        playDogruSesi();   }
void geriBildirimDogumGunu()  { ledPlayEvent(&DESEN_DOGUMGUNU);    playKutlamaSesi(); }
void geriBildirimYetkisiz()   { ledPlayEvent(&DESEN_YETKISIZ);     playHataSesi();    }
void geriBildirimBilinmeyen() { ledPlayEvent(&DESEN_BILINMEYEN);   playHataSesi();    }
void geriBildirimSunucuYok()  { ledPlayEvent(&DESEN_SUNUCU_HATA);  playHataSesi();    }
void geriBildirimSaatYok()    { ledPlayEvent(&DESEN_SAAT_YOK);     playUyariSesi();   }
void geriBildirimSifirlama()  { ledPlayEvent(&DESEN_SIFIRLAMA);    playHataSesi();    }

// Kurulum modu bir OLAY değil, süregelen bir durumdur: ambient katmanına
// yazılır ki cihaz portalde kaldığı sürece desen dönmeye devam etsin.
// statusTick() portal modunda hiç çağrılmadığı için desen ezilmez.
void geriBildirimKurulumModu() { ledSetAmbient(&DESEN_KURULUM);    playAcilisSesi();  }

// ============================================================
//  geriBildirimBekle()  —  yalnızca setup() için
//  setup()'ta connectWiFi() saniyelerce bloklar; açılış melodisi bu
//  bekleme boyunca tek notada donup sürekli ton olarak kalmasın diye
//  WiFi'ye geçmeden önce burada bitirilir.
// ============================================================
void geriBildirimBekle() {
  while (audioBusy() || ledEventBusy()) {
    audioTick();
    ledTick();
    delay(2);
  }
}
