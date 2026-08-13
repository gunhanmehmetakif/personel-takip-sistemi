# 📇 RFID Personel Takip Sistemi (PTS) — v4

ESP32 tabanlı NFC/RFID kart okuyucu. Kart okunduğunda yerel ağdaki bir **PC uygulamasına** HTTP isteği atar; personel eşleştirme, yetki kontrolü, günlük giriş/çıkış sayacı, doğum günü kontrolü ve kayıtların kalıcı tutulması PC uygulamasında yapılır. ESP32 sadece kart okuma + **LED/ses geri bildirimi** sağlayan bir istemcidir — kendi başına hiçbir veri saklamaz.

> **v4'te ne değişti:** TFT ekran tamamen kaldırıldı, okuyucu **RC522 (SPI) yerine PN532 (I2C)** oldu. Ekranın taşıdığı bütün bilgi artık **iki LED'in renk + ritim diline** sıkıştırıldı. Buna bağlı olarak hem LED hem ses motoru yeniden yazıldı: ikisi de artık bloklamıyor (v3'te bir hata sesi ana döngüyü yarım saniye durduruyordu). Admin kartı özelliği kaldırıldı — IP'yi gösterecek ekran kalmadı.
>
> Önceki sürümler: `v1` (tek dosyalık, I2C LCD), `v2` (modüler, SD kart + web arayüzü), `v3` (SD kart kaldırıldı, veri işleme PC uygulamasına taşındı — bkz. [`API.md`](API.md)).

## 🚦 Durum Dili — LED ve Ses

Ekran olmadığı için **cihazın söylediği her şey burada**. Tanımların tek kaynağı [`status.cpp`](status.cpp).

> **Temel kural: 🔴 kırmızı = sorun, 🟢 yeşil = olumlu sonuç.** Hiçbir hata sinyalinde yeşil yanmaz — bir hatada yeşil görmek "başarılı" diye okunur ve yanıltır. Hatalar birbirinden yalnızca **flaş sayısı ve ritimle** ayrışır.

### Bekleme durumları (sessiz — sadece LED)

Öncelik sırasıyla; ilk eşleşen kazanır. Üçü de kırmızı olduğu için ayırt edici tek şey **flaş sayısıdır**: sayması kolay olsun diye üç desende de flaş süresi (200 ms) ve flaşlar arası boşluk (250 ms) aynıdır, gruplar arasında uzun bir sessizlik vardır ve çevrim üçünde de tam 2 saniyedir.

| Durum | LED | Ritim | Anlamı |
|---|---|---|---|
| WiFi yok | 🔴 Kırmızı | **1** flaş | Ağa bağlanamıyor |
| Sunucu yok | 🔴 Kırmızı | **2** flaş | WiFi var, PC uygulamasına ulaşılamıyor |
| Başka sorun | 🔴 Kırmızı | **3** flaş | Sunucu OK ama saat senkronu yok veya PN532 arızalı |
| Normal | — | LED'ler kapalı | Her şey yolunda, kart bekleniyor |

Yanan LED = dikkat gerektiren bir durum. Detay için seri monitör (115200) `[DURUM]` satırlarını basar; "başka sorun" durumunda hangisinin bozuk olduğunu (saat mi, PN532 mi) ayrıca yazar.

Bekleme durumları **sessizdir**; ses yalnızca kart okuma olaylarında çıkar. Durum her değiştiğinde tek seferlik bip istenirse `config.h` → `STATUS_CHANGE_BEEP 1`.

### Kart okuma olayları (LED + ses)

Olay geri bildirimi bekleme desenini geçici olarak bastırır, bitince kendiliğinden geri döner. Aynı kural geçerlidir: **kart kabul edildiyse yeşil, edilmediyse kırmızı.** Dört hata olayı kendi aralarında ritimle ayrışır, ayrıca sesleri de farklıdır.

| Olay | LED | Ses |
|---|---|---|
| Açılış | 🔴 → 🟢 (lamba testi) | Açılış melodisi |
| Giriş | 🟢 sabit 1,2 sn | Doğru sesi |
| Çıkış | 🟢 2 flaş | Doğru sesi |
| Doğum günü | 🟢 6 flaş | Kutlama melodisi |
| Yetki yok | 🔴 4 hızlı flaş | Hata sesi |
| Bilinmeyen kart | 🔴 2 uzun flaş | Hata sesi |
| Sunucuya ulaşılamadı | 🔴 3 flaş | Hata sesi |
| Saat yok (okuma reddedildi) | 🔴 tek uzun flaş | Uyarı sesi |

Olay desenleri bekleme desenleriyle karışmaz: bekleme desenlerinde her flaş grubunun ardından en az 0,9 saniyelik sessizlik vardır, olaylar ise kesintisiz akıp biter ve zaten kart okutmanın hemen ardından gelir.

## 🎯 Özellikler

- ✅ PN532 ile NFC/RFID kart okuma (I2C)
- ✅ İki LED + hoparlörle tam durum bildirimi — ekran gerektirmez
- ✅ Bloklamayan LED ve ses motorları; ana döngüde `delay()` yok
- ✅ PC uygulamasından gelen sonuca göre giriş/çıkış ve doğum günü geri bildirimi
- ✅ API-key korumalı HTTP istemcisi (bkz. [`API.md`](API.md))
- ✅ NTP ile otomatik saat senkronizasyonu
- ✅ PN532 sağlık izleme + otomatik kurtarma
- ✅ PC sunucusu için periyodik canlılık kontrolü
- ✅ Aynı kartın çift kaydını önleme (`CARD_REPEAT_MS`)
- ✅ Gece 03:00 otomatik yeniden başlatma (heap parçalanmasına karşı)

## 🧩 Modüler Yapı

```
lcd___Kopya__2_.ino → Ana dosya (setup/loop + kart işleme)
config.h            → Tüm sabitler ve pin tanımları (gitignore'da — kendi config.h'nizi oluşturun)
globals.h/.cpp      → Global nesneler ve durum bayrakları
led.h/.cpp          → Bloklamayan LED desen motoru
audio.h/.cpp        → Bloklamayan hoparlör/melodi motoru (LEDC donanım PWM)
status.h/.cpp       → Sistem durumu + LED/ses geri bildirim dilinin tek sözlüğü
rfid.h/.cpp         → PN532 kart okuma + sağlık monitörü
text_utils.h/.cpp   → Türkçe→ASCII dönüştürme (seri port çıktısı için)
api_client.h/.cpp   → PC uygulamasıyla HTTP API iletişimi (bkz. API.md)
wifi_helper.h/.cpp  → WiFi bağlantısı, NTP, ISO zaman damgası
extras/pn532_test/  → v4 donanım doğrulama sketch'i (ana firmware'in parçası değil)
extras/rc522_test/  → v3 RC522 tanı sketch'i (eski donanım — arşiv)
extras/sd_tani/     → v2 SD kart tanı sketch'i (eski donanım — arşiv)
```

## 🛠️ Gerekli Donanım

- **ESP32** Development Board
- **PN532** NFC/RFID Okuyucu Modülü — **I2C moduna alınmış olmalı** (modül üzerindeki DIP anahtarlar: SEL0=ON, SEL1=OFF)
- **Kırmızı ve Yeşil LED** (uygun seri dirençlerle)
- **8Ω 0.25W hoparlör** (veya pasif buzzer)
- **Breadboard** ve bağlantı kabloları
- **Bir PC/sunucu** (aynı yerel ağda) — [`API.md`](API.md) sözleşmesine uyan kendi uygulamanızı çalıştırmanız gerekir

### Pin Bağlantıları

| İşlev | ESP32 Pini |
|---|---|
| Kırmızı LED | 33 |
| Yeşil LED | 25 |
| Hoparlör | 27 |
| PN532 SDA | 21 |
| PN532 SCL | 22 |
| PN532 IRQ | 2 |
| PN532 RSTO | 3 |

> ⚠️ **v3'ten yükseltiyorsanız:** 21/22 pinleri artık I2C hattıdır. Eski **RC522 modülü karttan sökülmelidir** — bu pinlerde asılı kalırsa I2C'yi bozar. Ayrıca **hoparlör kablosu 25'ten 27'ye taşınmalıdır** (25 artık yeşil LED). TFT ve eski SD modülü de artık kullanılmıyor.

Pin numaraları `config.h` üzerinden değiştirilebilir.

## 📚 Gerekli Kütüphaneler

Arduino IDE'de aşağıdaki kütüphaneleri yükleyin:

```
- WiFi, HTTPClient, WiFiClientSecure, Wire  (ESP32 ile birlikte gelir)
- Adafruit PN532        (Library Manager: "Adafruit PN532")
- Adafruit BusIO        (PN532'nin bağımlılığı — otomatik önerilir)
- ArduinoJson           (Library Manager: "ArduinoJson by Benoit Blanchon")
```

**Arduino ESP32 core 3.x gereklidir.** Hoparlör `ledcAttach(pin, frekans, çözünürlük)` ve `ledcWriteTone(pin, frekans)` API'sini kullanır; core 2.x'te bu imzalar yoktur ve kod derlenmez.

## ⚙️ Kurulum

1. **Kütüphaneleri Yükleyin**
   - Tools > Manage Libraries menüsünden yukarıdaki kütüphaneleri yükleyin
   - Tools > Board > Boards Manager'dan ESP32 core sürümünün **3.x** olduğunu doğrulayın

2. **config.h Oluşturun**
   - `config.h.example` dosyasını `config.h` olarak kopyalayın
   - WiFi SSID/şifre ve pin tanımlarını kendinize göre düzenleyin
   - `API_BASE_URL`'i PC uygulamanızın adresine (örn. `http://192.168.1.50:3100`), `API_KEY`'i PC uygulamanızla aynı gizli anahtara ayarlayın
   - **Yerel ağda `http://` kullanın.** `https://` de desteklenir (protokol otomatik seçilir) ama ESP32'de TLS el sıkışması 1.5–3 saniye sürer ve aralıklı zaman aşımlarına yol açar — ayrıntı için [`API.md`](API.md) → Taşıma
   - PC'nize router'dan **sabit IP rezervasyonu** yapın; IP değişirse cihaz sunucuyu bulamaz
   - `config.h`, `.gitignore`'da olduğu için GitHub'a yüklenmez

3. **PC Uygulamanızı Hazırlayın**
   - [`API.md`](API.md) dosyasındaki sözleşmeye uyan bir HTTP sunucusu yazın/çalıştırın (dil/framework serbest)
   - Personel listesi, yetki kontrolü, giriş/çıkış sayacı ve kayıt tutma PC tarafının sorumluluğundadır

4. **Donanımı Doğrulayın (önerilir)**
   - Ana firmware'i yüklemeden önce `extras/pn532_test/pn532_test.ino` sketch'ini yükleyin
   - `ESP32_Test` AP'sine bağlanıp (şifre `12345678`) tarayıcıdan LED, hoparlör ve kart okumayı tek tek test edin

5. **Yükleyin**
   - Board: ESP32 Dev Module, Upload Speed: 115200
   - Kodu ESP32'ye yükleyin

## 📱 Kullanım

1. Açılışta lamba testi (kırmızı→yeşil) ve açılış melodisi çalar; ardından WiFi'ye bağlanır, NTP ile saat senkronize eder ve PC sunucusuna canlılık kontrolü (`GET /api/v1/health`) yapar
2. Bundan sonra LED'ler yukarıdaki **Durum Dili** tablosuna göre davranır — normalde ikisi de kapalıdır
3. Kartı okutun — ESP32, `POST /api/v1/scan` ile PC'ye sorar ve sonuca göre LED + ses geri bildirimi verir
4. Aynı kart, okuyucudan kaldırılmadan veya `CARD_REPEAT_MS` (3 sn) geçmeden ikinci kez kaydedilmez

### PC API Entegrasyonu

ESP32'nin PC uygulamanızdan beklediği tam istek/yanıt formatı, kimlik doğrulama ve hata davranışı için bkz. **[`API.md`](API.md)**.

## 🔧 Sorun Giderme

Ekran olmadığı için ilk teşhis aracı **LED deseni**, ikincisi **seri monitör (115200)**.

**Kırmızı 1 flaş (WiFi yok):**
- SSID ve şifrenin doğru olduğundan emin olun
- 2.4GHz WiFi kullanın (ESP32, 5GHz desteklemiyor)
- Seri monitördeki `[WIFI] Koptu — sebep NN` satırı sebebi doğrudan söyler (201 = AP bulunamadı, 200 = sinyal zayıf, 15 = şifre yanlış)

**Kırmızı 2 flaş (sunucuya ulaşılamıyor):**
- PC uygulamanızın çalıştığından ve `API_BASE_URL`'in doğru olduğundan emin olun
- `API_KEY`'in ESP32 (`config.h`) ile PC uygulamanızda aynı olduğunu kontrol edin
- ESP32 ile PC'nin aynı yerel ağda olduğundan emin olun

Seri monitör her API çağrısı için tek satır teşhis basar:

```
[API] /scan -> 200 (7 ms, heap 118400)
```

| Kod | Anlam | Bakılacak yer |
|---|---|---|
| `200` | Başarılı | — |
| `401` | API anahtarı uyuşmuyor | `config.h` ↔ PC uygulaması |
| `-1` | Bağlantı kurulamadı | Sunucu kapalı, yanlış IP/port, güvenlik duvarı |
| `-11` | Yanıt okuma zaman aşımı | Sunucu yavaş yanıtlıyor; `API_TIMEOUT_MS` |
| `-5` | Bağlantı koptu | Wi-Fi kararsızlığı, zayıf sinyal |

Süre `https://` kullanırken 1500–3000 ms civarındaysa bu normaldir (TLS el sıkışması) — `http://`'ye geçmek istekleri ~5 ms'ye indirir. `heap` değeri turlar boyunca **stabil** kalmalıdır; sürekli düşüyorsa bellek sızıntısı vardır.

**Kırmızı 3 flaş (sunucu OK, başka sorun):**
- Seri monitördeki `[DURUM] ayrinti:` satırı hangisinin bozuk olduğunu söyler
- `saat=YOK` → NTP sunucularına erişilemiyor; internet bağlantısını/DNS'i kontrol edin. Saat yokken kart okumaları **reddedilir**
- `PN532=YOK` → kablolamayı kontrol edin; `[NFC]` satırları 10 saniyede bir kurtarma denemesini raporlar

**Kart hiç okunmuyor:**
- PN532'nin **I2C moduna** alındığından emin olun (DIP: SEL0=ON, SEL1=OFF)
- Modülün 3.3V'a bağlı olduğundan ve SDA/SCL'nin 21/22'ye gittiğinden emin olun
- Eski RC522 modülü söküldü mü? 21/22'de asılı kalırsa I2C çalışmaz
- Kartı okuyucuya 2-5 cm mesafeden yaklaştırın

**UID'ler tanınmıyor (her kart "bilinmeyen"):**
- Seri monitördeki `Kart: XXXXXXXX` satırındaki biçimi PC veritabanınızdakiyle karşılaştırın
- Firmware **ayraçsız büyük harf** üretir (`CE6D7900`). `extras/pn532_test` sketch'i ayraçlı (`CE:6D:79:00`) üretir — ikisini karıştırmayın

**Kod yüklenemiyor / aralıklı yükleme hatası:**
- GPIO2 (PN532 IRQ) bir strapping pinidir; boot anında yüksekte tutulursa yüklemeyi engelleyebilir. Yükleme sırasında IRQ kablosunu geçici olarak çıkarın veya IRQ'yu GPIO35'e taşıyın
- GPIO3 (PN532 RSTO) = U0RXD olduğundan seri porttan ESP32'ye **veri gönderilemez**; bu normaldir, çıktı ve yükleme etkilenmez

## 🔒 Güvenlik Notları

- WiFi şifrenizi ve `API_KEY`'inizi paylaşmayın; `config.h` dosyasını asla repoya eklemeyin
- PC uygulamanızı ve API'sini sadece güvenilir yerel ağdan erişilebilir tutun

## 📝 Lisans

**Bu proje TİCARİ KULLANIMA KAPALIDIR.**

Sadece kişisel, eğitim ve akademik amaçlar için kullanılabilir. Ticari kullanım için özel izin gereklidir. Detaylar için [LICENSE](LICENSE) dosyasına bakın.

## 👤 Geliştirici

Mehmet Akif

## 🤝 Katkıda Bulunma

Pull request'ler memnuniyetle karşılanır. Büyük değişiklikler için lütfen önce ne değiştirmek istediğinizi tartışmak üzere bir issue açın.

## 📧 İletişim

Sorularınız veya önerileriniz için issue açabilirsiniz.
