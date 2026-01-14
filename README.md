# 📇 RFID Personel Takip Sistemi (PTS)

ESP32 tabanlı RFID kart okuma ve personel takip sistemi. Personel giriş-çıkış kayıtlarını SD karta kaydeder, doğum günü kutlaması yapar ve web arayüzü üzerinden kayıtlara erişim sağlar.

## 🎯 Özellikler

- ✅ RFID kart okuma ve personel tanıma
- ✅ LCD ekranda hoş geldiniz/güle güle mesajları
- ✅ Giriş-çıkış kayıtlarını SD karta otomatik kaydetme
- ✅ Doğum günü kontrolü ve kutlama animasyonu
- ✅ LED ve buzzer ile görsel/sesli geri bildirim
- ✅ WiFi üzerinden web API ile kayıt yönetimi
- ✅ NTP ile otomatik saat senkronizasyonu
- ✅ Watchdog timer ile sistem kararlılığı

## 🛠️ Gerekli Donanım

- **ESP32** Development Board
- **MFRC522** RFID Okuyucu Modülü
- **SD Kart Modülü** (SPI)
- **16x2 I2C LCD Ekran** (0x27 adresi)
- **LED'ler**: Yeşil ve Kırmızı
- **Aktif Buzzer**
- **Direnç**: LED'ler için (220Ω önerilir)
- **Breadboard** ve bağlantı kabloları

## 📌 Pin Bağlantıları

### RFID (MFRC522)
| MFRC522 | ESP32 |
|---------|-------|
| SDA     | GPIO 5 (SS_PIN) |
| SCK     | GPIO 18 (SPI SCK) |
| MOSI    | GPIO 23 (SPI MOSI) |
| MISO    | GPIO 19 (SPI MISO) |
| RST     | GPIO 15 |
| 3.3V    | 3.3V |
| GND     | GND |

### SD Kart Modülü
| SD Modül | ESP32 |
|----------|-------|
| CS       | GPIO 4 |
| SCK      | GPIO 18 (SPI SCK) |
| MOSI     | GPIO 23 (SPI MOSI) |
| MISO     | GPIO 19 (SPI MISO) |
| VCC      | 5V veya 3.3V |
| GND      | GND |

### LCD (I2C)
| LCD | ESP32 |
|-----|-------|
| SDA | GPIO 21 (I2C SDA) |
| SCL | GPIO 22 (I2C SCL) |
| VCC | 5V |
| GND | GND |

### LED ve Buzzer
| Komponent | ESP32 Pin |
|-----------|-----------|
| Yeşil LED | GPIO 26 |
| Kırmızı LED | GPIO 25 |
| Buzzer | GPIO 27 |

## 📚 Gerekli Kütüphaneler

Arduino IDE'de aşağıdaki kütüphaneleri yükleyin:

```
- WiFi (ESP32 ile birlikte gelir)
- WebServer (ESP32 ile birlikte gelir)
- SPI (Arduino ile birlikte gelir)
- Wire (Arduino ile birlikte gelir)
- MFRC522 (Library Manager'dan: "MFRC522 by GithubCommunity")
- SD (Arduino ile birlikte gelir)
- LiquidCrystal_I2C (Library Manager'dan: "LiquidCrystal I2C by Frank de Brabander")
```

## ⚙️ Kurulum

1. **Kütüphaneleri Yükleyin**
   - Arduino IDE'yi açın
   - Tools > Manage Libraries menüsünden gerekli kütüphaneleri arayıp yükleyin

2. **WiFi Ayarlarını Yapın**
   - `pts.ino` dosyasını açın
   - Satır 13-14'te WiFi bilgilerinizi girin:
   ```cpp
   const char* ssid = "WiFi_Adiniz";
   const char* password = "WiFi_Sifreniz";
   ```

3. **Admin Kart ID'lerini Ayarlayın** (Opsiyonel)
   - Satır 722-723'te kendi admin kart ID'lerinizi ekleyin
   - Bu kartlar okutulduğunda LCD'de IP adresi gösterilir

4. **Personeller.txt Dosyasını Hazırlayın**
   - SD karta `Personeller.txt` adında bir dosya oluşturun
   - Format: `KART_ID,Ad Soyad,GG.AA` (örn: `A1B2C3D4,Ahmet Yılmaz,15.03`)
   - Sistem yoksa otomatik oluşturur

5. **Yükleyin**
   - Board: ESP32 Dev Module seçin
   - Upload Speed: 115200
   - Kodu ESP32'ye yükleyin

## 📱 Kullanım

### Temel Kullanım
1. Sistem açıldığında WiFi'ye otomatik bağlanır
2. LCD'de saat ve tarih görüntülenir
3. RFID kartı okutun
4. Personel tanınırsa hoş geldiniz/güle güle mesajı gösterilir
5. Kayıt otomatik olarak SD karta yazılır

### Doğum Günü Kutlaması
- Eğer okutma tarihi personelin doğum günüyse
- 5 saniyelik geri sayım başlar
- LED'ler ve buzzer ile kutlama efekti
- LCD'de "Doğum günün kutlu olsun!" mesajı

### Web API Kullanımı

Sistem WiFi'ye bağlandığında web API üzerinden kayıtlara erişebilirsiniz:

**IP Adresini Öğrenme:**
- Seri monitörden bakın veya
- Admin kartı okutarak LCD'de görün

**API Endpoint'leri:**

```
GET http://[ESP32_IP]/personeller
→ Personeller.txt dosyasının içeriğini döndürür

GET http://[ESP32_IP]/dosya_listesi
→ Kayıt dosyalarının listesini döndürür (JSON)

GET http://[ESP32_IP]/dosya_icerik?dosya=2026-01-14.txt
→ Belirtilen günün kayıtlarını döndürür

POST http://[ESP32_IP]/upload
→ Yeni Personeller.txt dosyası yükler (Body: dosya içeriği)
```

## 📁 Dosya Yapısı

```
SD Kart:
├── Personeller.txt          # Personel bilgileri
└── kayitlar/
    ├── 2026-01-14.txt      # Günlük kayıtlar
    ├── 2026-01-15.txt
    └── ...
```

**Kayıt Formatı:**
```
A1B2C3D4,2026-01-14 08:30:15
A1B2C3D4,2026-01-14 17:45:22
```

## 🔧 Sorun Giderme

**SD Kart Hatası:**
- SD kartın FAT32 formatında olduğundan emin olun
- Bağlantıları kontrol edin
- Farklı bir SD kart deneyin

**WiFi Bağlanamıyor:**
- SSID ve şifrenin doğru olduğundan emin olun
- 2.4GHz WiFi kullanın (ESP32, 5GHz desteklemiyor)
- Router'ın menzil içinde olduğundan emin olun

**RFID Okuma Sorunu:**
- MFRC522'nin 3.3V'a bağlı olduğundan emin olun
- Anten kabloları düzgün bağlı mı kontrol edin
- Kartı okuyucuya 2-5cm mesafeden yaklaştırın

**LCD Ekranda Görüntü Yok:**
- I2C adresini kontrol edin (0x27 veya 0x3F olabilir)
- Kontrast ayarını LCD arkasındaki potansiyometreden ayarlayın
- I2C bağlantılarını kontrol edin

## 🔒 Güvenlik Notları

- WiFi şifrenizi paylaşmayın
- Admin kart ID'lerini gizli tutun
- Güvenli bir ağ kullanın
- Web API'ye erişimi sınırlandırın

## 📝 Lisans

**Bu proje TİCARİ KULLANIMA KAPALIDIR.**

Sadece kişisel, eğitim ve akademik amaçlar için kullanılabilir. Ticari kullanım için özel izin gereklidir. Detaylar için [LICENSE](LICENSE) dosyasına bakın.

## 👤 Geliştirici

Mehmet Akif

## 🤝 Katkıda Bulunma

Pull request'ler memnuniyetle karşılanır. Büyük değişiklikler için lütfen önce ne değiştirmek istediğinizi tartışmak üzere bir issue açın.

## 📧 İletişim

Sorularınız veya önerileriniz için issue açabilirsiniz.
