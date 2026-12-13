# RFID Personel Takip Sistemi

Personelin kartını okutunca ışık ve sesle karşılayan, giriş/çıkış kaydını yerel ağdaki PC uygulamasına ileten ESP32 tabanlı, ekransız RFID cihazı.

![ESP32](https://img.shields.io/badge/ESP32-000000?logo=espressif&logoColor=white)
![Arduino](https://img.shields.io/badge/Arduino-00979D?logo=arduino&logoColor=white)
![PN532](https://img.shields.io/badge/NFC-PN532-blue)
![Lisans](https://img.shields.io/badge/Lisans-MIT-green)

![RFID Personel Takip Sistemi: v1, v4-v5 ve yeni nesil cihazlar](docs/vitrin/kapak.jpg)

## Cihazın hikâyesi

Personel kartını okutur, cihaz onu karşılar, giriş/çıkış kaydı tutulur. Bu fikir birkaç sürümde farklı biçimlerde çalıştı; bu depodaki kod en güncel olan v4-v5'tir.

| Sürüm | Tarih | Donanım | Kayıtlar nerede tutulur / gösterilir | Kod |
|---|---|---|---|---|
| v1 | 2026-01 | ESP32, MFRC522, 2x16 I2C LCD, LED, buzzer | Kayıtlar cihazda günlük dosyalar olarak durur. Bilgisayardaki [pts](https://github.com/gunhanmehmetakif/pts) masaüstü programı bunları çeker (`/dosya_listesi`, `/dosya_icerik`, `/personeller`, `/upload` uçları). | [etiket `v1`](https://github.com/gunhanmehmetakif/personel-takip-sistemi/tree/v1) |
| v2 | 2026-07 | Modüler kod, TFT ekran, SD kart | ESP32'nin kendi PIN korumalı web paneli: günlük ve aylık tablo, personel ekleme/silme, kayıt düzeltme. pts uçları geriye uyumluluk için durmaya devam etti. Panelin HTML/JS dosyaları SD kartta olduğu için repoda yok. | [etiket `v2`](https://github.com/gunhanmehmetakif/personel-takip-sistemi/tree/v2) |
| v3 | 2026-08 | v2 donanımı, SD kart kaldırıldı | Cihaz kayıt tutmaz. Her okutmada yerel ağdaki PC uygulamasına HTTP isteği atar, kayıt orada tutulur ([`API.md`](API.md)). | [etiket `v3`](https://github.com/gunhanmehmetakif/personel-takip-sistemi/tree/v3) |
| v4-v5 (bu dal) | 2026-08 | Ekran kaldırıldı; PN532 (I2C), iki LED, hoparlör | v3 ile aynı API. Ekranın yerini LED/ses durum dili aldı; Wi-Fi ve sunucu bilgileri kurulum portalından girilir. | [etiket `v5`](https://github.com/gunhanmehmetakif/personel-takip-sistemi/tree/v5) / `main` |
| Yeni nesil | 2026-11 | JC4827W543 dokunmatik ekran, PN532, QR | Çevrimdışı kuyruk ve panel bağlantısı. Ayrı repoda: [personel-takip-cihaz](https://github.com/gunhanmehmetakif/personel-takip-cihaz). | [personel-takip-cihaz](https://github.com/gunhanmehmetakif/personel-takip-cihaz) |

<p align="center">
  <img src="docs/vitrin/urun-v1.jpg" alt="v1 cihaz" width="380">
  <img src="docs/vitrin/urun-v5.jpg" alt="v4-v5 ekransız cihaz" width="380">
</p>

<p align="center">
  <img src="docs/surumler/v1-cihaz.gif" alt="v1: 2x16 LCD" width="300">
  <img src="docs/surumler/v3-ekransiz.gif" alt="v4-v5: ekransız" width="300">
  <br>
  <sub>Solda v1: 2x16 LCD. Sağda v4-v5: ekransız.</sub>
</p>

## Ne işe yarar

Personel kartını okuyucuya yaklaştırır. Cihaz kartı yerel ağdaki PC uygulamasına sorar ve cevaba göre iki LED ile hoparlörden haber verir: giriş kabul edilince yeşil ışık ve doğru sesi, yetkisiz ya da tanınmayan kartta kırmızı ışık ve hata sesi, doğum gününe denk gelen okutmada kutlama melodisi. Kimin giriş, kimin çıkış yaptığı PC uygulamasında tutulur; cihazın kendisi hiçbir kayıt saklamaz. Normal durumda iki LED de kapalıdır; yanan kırmızı LED bir sorun olduğunu söyler.

## Özellikler

- PN532 ile NFC/RFID kart okuma (I2C); aynı kartın çift okunmasını önleyen bekleme (`CARD_REPEAT_MS`)
- Her okutmada PC uygulamasına `POST /api/v1/scan` isteği; yanıta göre giriş, çıkış, yetki yok, bilinmeyen kart ya da doğum günü geri bildirimi
- Ekransız durum dili: renk ve ritimle ayrışan LED desenleri, melodilerle ses geri bildirimi
- Bloklamayan LED ve ses motorları; ana döngüde `delay()` yok
- Wi-Fi, sunucu adresi ve API anahtarı için cihazın kendi kurulum sayfası (captive portal); bilgiler kaynak koda gömülmez, cihazın flaşında (NVS) saklanır
- BOOT butonuyla fabrika ayarlarına dönüş
- `X-API-Key` başlığıyla anahtar korumalı HTTP istemcisi
- NTP ile saat senkronu; saat yoksa okuma reddedilir
- Sunucu için periyodik canlılık kontrolü (`GET /api/v1/health`), PN532 sağlık izleme ve otomatik kurtarma
- Gece 03:00'te otomatik yeniden başlatma

## Durum dili: LED ve ses

Ekran olmadığı için cihazın söylediği her şey LED ve sestedir. Tanımların tek kaynağı [`status.cpp`](status.cpp)'dir.

Temel kural: kırmızı sorun, yeşil olumlu sonuç demektir. Hiçbir hata sinyalinde yeşil yanmaz.

### Bekleme durumları (sessiz, yalnız LED)

Öncelik sırasıyla; ilk eşleşen kazanır. Üç arıza da kırmızıdır, yalnız flaş sayısıyla ayrışır.

| Durum | LED | Anlamı |
|---|---|---|
| WiFi yok | Kırmızı, 1 flaş | Ağa bağlanamıyor |
| Sunucu yok | Kırmızı, 2 flaş | Wi-Fi var, PC uygulamasına ulaşılamıyor |
| Başka sorun | Kırmızı, 3 flaş | Sunucu var ama saat senkronu yok ya da PN532 yanıt vermiyor |
| Normal | İki LED de kapalı | Her şey yolunda, kart bekleniyor |
| Kurulum modu | Kırmızı ve yeşil dönüşümlü | Cihaz kurulum sayfasında, ayar bekliyor |

Bekleme durumlarında ses çıkmaz. Durum değişince tek bip istenirse `config.h` içinde `STATUS_CHANGE_BEEP 1` yapılır.

### Olaylar (LED ve ses)

Olay geri bildirimi bekleme desenini geçici olarak bastırır, bitince kendiliğinden geri döner.

| Olay | LED | Ses |
|---|---|---|
| Açılış | Kırmızı, sonra yeşil (lamba testi) | Açılış melodisi |
| Giriş | Yeşil, 1,2 sn sabit | Doğru sesi |
| Çıkış | Yeşil, 2 flaş | Doğru sesi |
| Doğum günü | Yeşil, 6 flaş | Kutlama melodisi |
| Yetki yok | Kırmızı, 4 hızlı flaş | Hata sesi |
| Bilinmeyen kart | Kırmızı, 2 uzun flaş | Hata sesi |
| Sunucuya ulaşılamadı | Kırmızı, 3 flaş | Hata sesi |
| Saat yok (okuma reddedildi) | Kırmızı, tek uzun flaş | Uyarı sesi |
| Fabrika ayarları silindi | İki LED birden, 3 kez | Hata sesi |

Ayrıntı için seri monitör (115200) `[DURUM]` satırlarını basar.

## Donanım ve pinler

- ESP32 geliştirme kartı
- PN532 NFC/RFID modülü, I2C moduna alınmış (modül üzerindeki DIP anahtarlar: SEL0=ON, SEL1=OFF)
- Kırmızı ve yeşil LED (uygun seri dirençlerle)
- 8 ohm 0,25 W hoparlör (ya da pasif buzzer)
- Aynı yerel ağda çalışan, [`API.md`](API.md) sözleşmesine uyan bir PC uygulaması

| İşlev | ESP32 pini |
|---|---|
| Kırmızı LED | 33 |
| Yeşil LED | 25 |
| Hoparlör | 27 |
| PN532 SDA | 21 |
| PN532 SCL | 22 |
| PN532 IRQ | 2 |
| PN532 RSTO | 3 |
| Fabrika sıfırlama (BOOT) | 0 |

Pinler `config.h` içinden değiştirilebilir. PN532 3,3 V ile beslenir. v3 donanımından geçiliyorsa eski RC522 modülü karttan sökülmelidir; 21/22 pinlerinde asılı kalırsa I2C'yi bozar.

## Kurulum

1. Arduino IDE'ye ESP32 kart desteğini ekleyin. **ESP32 core 3.x gerekir**: hoparlör `ledcAttach` / `ledcWriteTone` API'sini kullanır, core 2.x'te kod derlenmez. Kart olarak "ESP32 Dev Module" seçin.
2. Kütüphane Yöneticisi'nden şunları yükleyin: `Adafruit PN532` (bağımlılığı `Adafruit BusIO` ile birlikte) ve `ArduinoJson` (Benoit Blanchon). `WiFi`, `HTTPClient`, `WiFiClientSecure`, `Wire` ESP32 paketiyle gelir.
3. `config.h.example` dosyasını `config.h` olarak kopyalayın. Wi-Fi şifresi, sunucu adresi ve API anahtarı bu dosyada yoktur; yalnız pinler, zaman aşımları ve kurulum ağı adı/şifresi (`SETUP_AP_SSID_PREFIX`, `SETUP_AP_PASSWORD`) burada ayarlanır. `config.h` `.gitignore`'dadır, repoya girmez.
4. İsteğe bağlı: ana firmware'den önce `extras/pn532_test/pn532_test.ino` ile okuyucuyu, LED'leri ve hoparlörü tek tek doğrulayın.
5. `lcd.ino` dosyasını açıp derleyin ve ESP32'ye yükleyin. Seri monitör hızı 115200'dür.

### Kurulum portalı (ilk açılış)

Cihazda kayıtlı ayar yoksa kendi Wi-Fi ağını açar ve LED'ler kırmızı/yeşil dönüşümlü yanar.

1. Telefondan `PTS-Kurulum-XXXX` ağına bağlanın (XXXX cihazın MAC adresinin son iki baytıdır). Şifre `config.h` içindeki `SETUP_AP_PASSWORD` değeridir (örnek dosyada `kurulum1234`).
2. Kurulum sayfası kendiliğinden açılır; açılmazsa tarayıcıdan `http://192.168.4.1` adresine gidin.
3. Listeden Wi-Fi ağınızı seçip şifresini girin.
4. PC uygulamasının adresini (örnek: `http://192.168.1.50:3100`) ve API anahtarını girin.
5. Kaydedin. Cihaz yeniden başlar ve normal çalışmaya geçer.

Kurulumdan sonraki ilk bağlantı 45 saniye içinde kurulamazsa (çoğunlukla şifre yanlıştır) cihaz portala geri döner. Bağlantı bir kez doğrulandıktan sonra sonraki kopmalar portalı açmaz.

Ayarları silmek için cihaz çalışırken BOOT butonunu 3 saniye basılı tutun; iki LED birden 3 kez yanar ve cihaz kurulum moduna döner. Açılış anında BOOT'a basmayın, kart bootloader'a girer.

Yerel ağda `http://` kullanın. `https://` de desteklenir (self-signed sertifika kabul edilir, doğrulanmaz) ama ESP32'de TLS el sıkışması 1,5-3 saniye sürer ve aralıklı zaman aşımına yol açar. PC'ye router'dan sabit IP rezervasyonu yapın; IP değişirse cihaz sunucuyu bulamaz.

## PC uygulaması ile iletişim

Cihaz yerel ağdaki PC uygulamasıyla HTTP üzerinden konuşur. Personel eşleştirme, yetki kontrolü, günlük giriş/çıkış sayacı, doğum günü kontrolü ve kayıtların saklanması PC tarafının işidir.

- Her istekte `X-API-Key` başlığı gider; anahtar eşleşmezse sunucu `401` döndürmelidir.
- `GET /api/v1/health`: canlılık kontrolü, açılışta ve varsayılan 30 saniyede bir çağrılır.
- `POST /api/v1/scan`: her kart okumasında çağrılır, yanıttaki `status` alanı `ok`, `unauthorized` ya da `unknown` olur.
- `200` dışında bir yanıt ya da zaman aşımı olursa okuma kaydedilmez; cihazda tampon ya da yeniden deneme yoktur.

Ayrıntılı sözleşme: [`API.md`](API.md).

## Sorun giderme

İlk teşhis aracı LED deseni, ikincisi seri monitördür (115200).

- **Kırmızı 1 flaş (Wi-Fi yok):** 2,4 GHz ağ kullanın (ESP32 5 GHz desteklemez). Seri monitördeki `[WIFI] Koptu` satırı sebebi söyler. Bilgiler yanlışsa BOOT ile sıfırlayıp portaldan yeniden girin.
- **Kırmızı 2 flaş (sunucu yok):** PC uygulaması çalışıyor mu, adres ve API anahtarı doğru mu, ikisi aynı ağda mı kontrol edin. Her API çağrısı için seri monitörde `[API] /scan -> 200 (7 ms, ...)` gibi bir satır çıkar; `401` anahtar uyuşmazlığı, `-1` bağlantı kurulamadı, `-11` yanıt zaman aşımıdır.
- **Kırmızı 3 flaş (başka sorun):** `[DURUM] ayrinti:` satırı saatin mi PN532'nin mi bozuk olduğunu söyler. Saat yoksa NTP'ye erişim (internet, DNS) kontrol edilir; saat yokken okumalar reddedilir. PN532 için kablolamaya bakın.
- **Kart okunmuyor:** PN532 I2C modunda mı (SEL0=ON, SEL1=OFF), 3,3 V ve SDA/SCL 21/22 bağlı mı, eski RC522 sökülmüş mü, kart 2-5 cm yakınlıkta mı.
- **Her kart "bilinmeyen":** Firmware UID'yi ayraçsız büyük harfle üretir (`CE6D7900`); PC tarafındaki biçimle karşılaştırın.
- **Kod yüklenemiyor:** GPIO2 (PN532 IRQ) strapping pinidir; yükleme sırasında IRQ kablosunu geçici çıkarın. GPIO3 (RSTO) seri RX pinidir, bu yüzden seri porttan cihaza veri gönderilemez; çıktı ve yükleme etkilenmez.

## Proje yapısı

```
lcd.ino              Ana dosya (setup / loop, kart işleme)
config.h.example     Ayar şablonu (config.h olarak kopyalanır)
settings.h/.cpp      Kalıcı ayarlar (Wi-Fi, sunucu adresi, API anahtarı; NVS)
portal.h/.cpp        Kurulum portalı (captive portal) ve BOOT butonu
portal_page.h        Kurulum sayfasının gömülü HTML/CSS/JS'i
globals.h/.cpp       Global nesneler ve durum bayrakları
led.h/.cpp           Bloklamayan LED desen motoru
audio.h/.cpp         Bloklamayan hoparlör/melodi motoru (LEDC PWM)
status.h/.cpp        Sistem durumu ve LED/ses durum dilinin sözlüğü
rfid.h/.cpp          PN532 kart okuma ve sağlık izleme
text_utils.h/.cpp    Türkçe karakterleri ASCII'ye çevirme (seri çıktı için)
api_client.h/.cpp    PC uygulamasıyla HTTP iletişimi
wifi_helper.h/.cpp   Wi-Fi, NTP, bağlantı bakımı
API.md               PC uygulaması API sözleşmesi
extras/              Yardımcı sketch'ler (pn532_test; rc522_test ve sd_tani eski donanım için)
docs/surumler/       Sürüm görselleri
```

## İlgili projeler

<table>
<tr>
<td width="360"><a href="https://github.com/gunhanmehmetakif/pts"><img src="https://raw.githubusercontent.com/gunhanmehmetakif/pts/main/docs/vitrin/kapak.jpg" width="340" alt="pts"></a></td>
<td><b><a href="https://github.com/gunhanmehmetakif/pts">pts</a></b><br>v1 cihazının kayıtlarını Wi-Fi üzerinden çeken masaüstü programı (Python, Tkinter): günlük ve aylık tablo, kayıt düzeltme, mesai ücreti, Excel çıktısı.</td>
</tr>
</table>

- **PC uygulaması (v3-v5 cihazın bağlandığı entegrasyon sunucusu):** Kodbox entegrasyon projesinin parçası, yakında.
- **Yeni nesil cihaz** ([personel-takip-cihaz](https://github.com/gunhanmehmetakif/personel-takip-cihaz)): dokunmatik ekran, kart + QR, çevrimdışı kuyruk, 3D baskı kasa.

## Lisans

MIT. Ayrıntı için [LICENSE](LICENSE) dosyasına bakın.
