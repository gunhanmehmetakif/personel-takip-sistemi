# 📇 RFID Personel Takip Sistemi (PTS) — v3

ESP32 tabanlı RFID kart okuyucu. Kart okunduğunda yerel ağdaki bir **PC uygulamasına** HTTP isteği atar; personel eşleştirme, yetki kontrolü, günlük giriş/çıkış sayacı, doğum günü kontrolü ve kayıtların kalıcı tutulması PC uygulamasında yapılır. ESP32 sadece kart okuma + TFT ekran/ses/LED geri bildirimi sağlayan bir istemcidir — kendi başına hiçbir veri saklamaz.

> Bu, projenin üçüncü sürümüdür (v3). Önceki sürümlere `v1` (tek dosyalık, I2C LCD) ve `v2` (modüler, SD kart + ESP32 üzerinde web arayüzü) etiketlerinden ulaşabilirsiniz. v3'te SD kart tamamen kaldırıldı; tüm veri işleme ayrı bir PC uygulamasına taşındı (bkz. [`API.md`](API.md)).

## 🎯 Özellikler

- ✅ RFID kart okuma
- ✅ TFT ekranda saat, durum çipleri (WiFi/Sunucu/Saat) ve hoş geldiniz/güle güle mesajları
- ✅ PC uygulamasından gelen sonuca göre giriş/çıkış gösterimi ve doğum günü kutlama animasyonu
- ✅ LED ve buzzer ile görsel/sesli geri bildirim
- ✅ API-key korumalı HTTP istemcisi (bkz. [`API.md`](API.md))
- ✅ NTP ile otomatik saat senkronizasyonu
- ✅ RFID okuyucu sağlık izleme (periyodik firmware kontrolü)
- ✅ PC sunucusu için periyodik canlılık kontrolü ("Sunucu" durum çipi)

## 🧩 Modüler Yapı

```
lcd.ino             → Ana dosya (setup/loop)
config.h            → Tüm sabitler ve pin tanımları (gitignore'da — kendi config.h'nizi oluşturun)
globals.h/.cpp      → Global nesneler ve değişkenler
display.h/.cpp      → TFT ekran fonksiyonları
audio.h/.cpp        → Hoparlör/ses fonksiyonları
led.h               → LED kontrol yardımcıları (inline)
rfid.h/.cpp         → RFID okuyucu fonksiyonları + sağlık monitörü
text_utils.h/.cpp   → Türkçe→ASCII dönüştürme (TFT için)
api_client.h/.cpp   → PC uygulamasıyla HTTP API iletişimi (bkz. API.md)
wifi_helper.h/.cpp  → WiFi bağlantısı, NTP, tarih yardımcıları
extras/sd_tani/     → SD kart tanı/test yardımcı sketch'i (ana firmware'in parçası değil)
```

## 🛠️ Gerekli Donanım

- **ESP32** Development Board
- **MFRC522** RFID Okuyucu Modülü
- **TFT Ekran** (TFT_eSPI kütüphanesi ile uyumlu, örn. ILI9341/ST7789)
- **LED'ler**: Yeşil ve Kırmızı (opsiyonel — `config.h`'de devre dışı bırakılabilir)
- **Aktif Buzzer** (hoparlör)
- **Breadboard** ve bağlantı kabloları
- **Bir PC/sunucu** (aynı yerel ağda) — [`API.md`](API.md) sözleşmesine uyan kendi uygulamanızı çalıştırmanız gerekir

Donanım pin numaraları `config.h` üzerinden tanımlanır (RFID `RST_PIN`/`SS_PIN`, buzzer `SPEAKER_PIN`, LED'ler `LED_GREEN_PIN`/`LED_RED_PIN`). TFT bağlantıları TFT_eSPI kütüphanesinin kendi `User_Setup.h` dosyasından yapılandırılır.

## 📚 Gerekli Kütüphaneler

Arduino IDE'de aşağıdaki kütüphaneleri yükleyin:

```
- WiFi (ESP32 ile birlikte gelir)
- HTTPClient (ESP32 ile birlikte gelir)
- WiFiClientSecure (ESP32 ile birlikte gelir — HTTPS için)
- SPI (Arduino ile birlikte gelir)
- MFRC522 (Library Manager'dan: "MFRC522 by GithubCommunity")
- TFT_eSPI (Library Manager'dan: "TFT_eSPI by Bodmer")
- ArduinoJson (Library Manager'dan: "ArduinoJson by Benoit Blanchon")
```

## ⚙️ Kurulum

1. **Kütüphaneleri Yükleyin**
   - Arduino IDE'yi açın
   - Tools > Manage Libraries menüsünden gerekli kütüphaneleri arayıp yükleyin
   - TFT_eSPI kütüphanesini kendi ekranınıza göre yapılandırın (`User_Setup.h`)

2. **config.h Oluşturun**
   - `config.h.example` dosyasını `config.h` olarak kopyalayın
   - WiFi SSID/şifre ve pin tanımlarını kendinize göre düzenleyin
   - `API_BASE_URL`'i PC uygulamanızın adresine (örn. `http://192.168.1.50:5000`), `API_KEY`'i PC uygulamanızla aynı gizli anahtara ayarlayın
   - `config.h`, `.gitignore`'da olduğu için GitHub'a yüklenmez

3. **Admin Kart UID'lerini Ayarlayın**
   - `globals.cpp` içindeki `ADMIN_UIDS` listesine kendi kart UID'lerinizi girin
   - Bu kartlar okutulduğunda ekranda IP adresi gösterilir (PC'ye hiç sorulmaz)

4. **PC Uygulamanızı Hazırlayın**
   - [`API.md`](API.md) dosyasındaki sözleşmeye uyan bir HTTP sunucusu yazın/çalıştırın (dil/framework serbest)
   - Personel listesi, yetki kontrolü, giriş/çıkış sayacı ve kayıt tutma PC tarafının sorumluluğundadır

5. **Yükleyin**
   - Board: ESP32 Dev Module seçin
   - Upload Speed: 115200
   - Kodu ESP32'ye yükleyin

## 📱 Kullanım

1. Sistem açıldığında WiFi'ye otomatik bağlanır, NTP ile saat senkronize eder ve PC sunucusuna bir canlılık kontrolü (`GET /api/v1/health`) yapar
2. Ekranda saat, tarih ve bağlantı durumu (WiFi/Sunucu/Saat) çipleri gösterilir
3. RFID kartı okutun — ESP32, `POST /api/v1/scan` ile PC'ye sorar ve sonuca göre:
   - **Bilinen ve yetkili** → hoş geldiniz/güle güle mesajı (PC'nin belirlediği giriş/çıkış durumuna göre)
   - **Bilinen ama yetkisiz** → "Yetki Yok!"
   - **Bilinmeyen kart** → "Kimsin Sen!"
   - **PC'ye ulaşılamıyor** → "Sunucuya Ulaşılamıyor", kayıt tutulmaz (bkz. [`API.md`](API.md) — Hata Davranışı)
4. Doğum günü eşleşirse kutlama animasyonu (LED + buzzer + ekran) tetiklenir
5. Admin kartı okutarak ekranda cihazın IP adresini görebilirsiniz (bu okuma PC'ye gönderilmez)

### PC API Entegrasyonu

ESP32'nin PC uygulamanızdan beklediği tam istek/yanıt formatı, kimlik doğrulama ve hata davranışı için bkz. **[`API.md`](API.md)**.

## 🔧 Sorun Giderme

**Sunucuya Ulaşılamıyor:**
- PC uygulamanızın çalıştığından ve `API_BASE_URL`'in doğru olduğundan emin olun
- `API_KEY`'in ESP32 (`config.h`) ile PC uygulamanızda aynı olduğunu kontrol edin
- ESP32 ile PC'nin aynı yerel ağda olduğundan emin olun
- Seri Monitör'den `[API]` ile başlayan hata loglarını inceleyin

**WiFi Bağlanamıyor:**
- SSID ve şifrenin doğru olduğundan emin olun
- 2.4GHz WiFi kullanın (ESP32, 5GHz desteklemiyor)

**RFID Okuma Sorunu:**
- MFRC522'nin 3.3V'a bağlı olduğundan emin olun
- Kartı okuyucuya 2-5cm mesafeden yaklaştırın
- `RFID_HEALTH_MS` periyodik sağlık kontrolü loglarını seri monitörden izleyin

**TFT Ekranda Görüntü Yok:**
- TFT_eSPI `User_Setup.h` dosyasının ekran modelinizle eşleştiğinden emin olun
- SPI bağlantılarını kontrol edin

## 🔒 Güvenlik Notları

- WiFi şifrenizi ve `API_KEY`'inizi paylaşmayın; `config.h` dosyasını asla repoya eklemeyin
- Admin kart UID'lerini gizli tutun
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
