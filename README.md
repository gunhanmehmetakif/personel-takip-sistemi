# 📇 RFID Personel Takip Sistemi (PTS) — v2

ESP32 tabanlı RFID kart okuma ve personel takip sistemi. Personel giriş-çıkış kayıtlarını SD karta kaydeder, doğum günü kutlaması yapar ve PIN korumalı bir web arayüzü üzerinden kayıtları/personel listesini yönetir.

> Bu, projenin ikinci sürümüdür (v2). Tek dosyalık ilk sürüme (I2C LCD tabanlı) [`v1`](../../releases/tag/v1) etiketinden ulaşabilirsiniz. v2, kodu modüler dosyalara ayırır ve I2C LCD yerine TFT ekran (TFT_eSPI) kullanır.

## 🎯 Özellikler

- ✅ RFID kart okuma ve personel tanıma
- ✅ TFT ekranda saat, durum çipleri (WiFi/SD/saat) ve hoş geldiniz/güle güle mesajları
- ✅ Giriş-çıkış kayıtlarını SD karta otomatik kaydetme
- ✅ Doğum günü kontrolü ve kutlama animasyonu
- ✅ LED ve buzzer ile görsel/sesli geri bildirim
- ✅ PIN + token tabanlı korumalı web arayüzü (REST API + basit SPA)
- ✅ NTP ile otomatik saat senkronizasyonu
- ✅ RFID okuyucu sağlık izleme (periyodik firmware kontrolü)

## 🧩 Modüler Yapı

```
lcd.ino            → Ana dosya (setup/loop)
config.h           → Tüm sabitler ve pin tanımları (gitignore'da — kendi config.h'nizi oluşturun)
globals.h/.cpp     → Global nesneler ve değişkenler
display.h/.cpp     → TFT ekran fonksiyonları
audio.h/.cpp       → Hoparlör/ses fonksiyonları
led.h              → LED kontrol yardımcıları (inline)
rfid.h/.cpp        → RFID okuyucu fonksiyonları + sağlık monitörü
sdcard.h/.cpp      → SD kart okuma/yazma (daimi mount mimarisi)
personnel.h/.cpp   → Personel eşleme ve Türkçe→ASCII dönüştürme
wifi_helper.h/.cpp → WiFi bağlantısı, NTP, tarih yardımcıları
web_server.h/.cpp  → HTTP sunucu + REST API + SPA arayüzü
extras/sd_tani/    → SD kart tanı/test yardımcı sketch'i
```

## 🛠️ Gerekli Donanım

- **ESP32** Development Board
- **MFRC522** RFID Okuyucu Modülü
- **SD Kart Modülü** (SPI)
- **TFT Ekran** (TFT_eSPI kütüphanesi ile uyumlu, örn. ILI9341/ST7789)
- **LED'ler**: Yeşil ve Kırmızı (opsiyonel — `config.h`'de devre dışı bırakılabilir)
- **Aktif Buzzer** (hoparlör)
- **Breadboard** ve bağlantı kabloları

Donanım pin numaraları `config.h` üzerinden tanımlanır (RFID `RST_PIN`/`SS_PIN`, SD `SD_CS_PIN`, buzzer `SPEAKER_PIN`, LED'ler `LED_GREEN_PIN`/`LED_RED_PIN`). TFT bağlantıları TFT_eSPI kütüphanesinin kendi `User_Setup.h` dosyasından yapılandırılır.

## 📚 Gerekli Kütüphaneler

Arduino IDE'de aşağıdaki kütüphaneleri yükleyin:

```
- WiFi (ESP32 ile birlikte gelir)
- WebServer (ESP32 ile birlikte gelir)
- SPI (Arduino ile birlikte gelir)
- SD (Arduino ile birlikte gelir)
- MFRC522 (Library Manager'dan: "MFRC522 by GithubCommunity")
- TFT_eSPI (Library Manager'dan: "TFT_eSPI by Bodmer")
```

## ⚙️ Kurulum

1. **Kütüphaneleri Yükleyin**
   - Arduino IDE'yi açın
   - Tools > Manage Libraries menüsünden gerekli kütüphaneleri arayıp yükleyin
   - TFT_eSPI kütüphanesini kendi ekranınıza göre yapılandırın (`User_Setup.h`)

2. **config.h Oluşturun**
   - `config.h.example` dosyasını `config.h` olarak kopyalayın
   - WiFi SSID/şifre, PIN kodu ve pin tanımlarını kendinize göre düzenleyin
   - `config.h`, `.gitignore`'da olduğu için GitHub'a yüklenmez

3. **Admin Kart UID'lerini Ayarlayın**
   - `globals.cpp` içindeki `ADMIN_UIDS` listesine kendi kart UID'lerinizi girin
   - Bu kartlar okutulduğunda ekranda IP adresi gösterilir

4. **Personeller.txt Dosyasını Hazırlayın**
   - `Personeller.txt.example` dosyasını referans alarak SD karta `Personeller.txt` oluşturun
   - Format: `KART_ID,Ad Soyad,GG.AA` (örn: `A1B2C3D4,Ahmet Yılmaz,15.03`)

5. **Yükleyin**
   - Board: ESP32 Dev Module seçin
   - Upload Speed: 115200
   - Kodu ESP32'ye yükleyin

## 📱 Kullanım

1. Sistem açıldığında WiFi'ye otomatik bağlanır ve NTP ile saat senkronize eder
2. Ekranda saat, tarih ve bağlantı durumu (WiFi/SD/saat) çipleri gösterilir
3. RFID kartı okutun — personel tanınırsa hoş geldiniz/güle güle mesajı gösterilir ve kayıt SD karta yazılır
4. Doğum günü eşleşirse kutlama animasyonu (LED + buzzer + ekran) tetiklenir
5. Admin kartı okutarak ekranda cihazın IP adresini görebilirsiniz

### Web Arayüzü / REST API

Web arayüzü PIN kodu ile giriş (`/api/login`) ve süreli token doğrulaması kullanır (bkz. `config.h`: `PIN_CODE`, `TOKEN_VALIDITY_MS`, `LOGIN_MAX_ATTEMPTS`).

Başlıca uç noktalar (`web_server.cpp`):

```
GET  /                      → SPA arayüzü
GET  /api/personeller       → Personel listesi
GET  /api/gunluk            → Günlük kayıtlar
GET  /api/aylik             → Aylık özet
GET  /api/dosyalar          → Kayıt dosyaları listesi
POST /api/login             → PIN ile giriş, token döner
POST /api/personel_ekle     → Personel ekle
POST /api/personel_sil      → Personel sil
POST /api/personel_duzenle  → Personel düzenle
POST /api/kayit_duzenle     → Kayıt düzenle
```

## 🔧 Sorun Giderme

**SD Kart Hatası:**
- SD kartın FAT32 formatında olduğundan emin olun
- Bağlantıları kontrol edin; gerekirse `SD_SPI_HZ_SAFE` düşük hızını deneyin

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

- WiFi şifrenizi ve PIN kodunuzu paylaşmayın; `config.h` dosyasını asla repoya eklemeyin
- Admin kart UID'lerini gizli tutun
- Güvenli bir ağ kullanın, web API'ye erişimi sınırlandırın

## 📝 Lisans

**Bu proje TİCARİ KULLANIMA KAPALIDIR.**

Sadece kişisel, eğitim ve akademik amaçlar için kullanılabilir. Ticari kullanım için özel izin gereklidir. Detaylar için [LICENSE](LICENSE) dosyasına bakın.

## 👤 Geliştirici

Mehmet Akif

## 🤝 Katkıda Bulunma

Pull request'ler memnuniyetle karşılanır. Büyük değişiklikler için lütfen önce ne değiştirmek istediğinizi tartışmak üzere bir issue açın.

## 📧 İletişim

Sorularınız veya önerileriniz için issue açabilirsiniz.
