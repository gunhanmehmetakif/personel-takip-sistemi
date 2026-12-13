# PC Uygulaması API Sözleşmesi

ESP32 (RFID okuyucu), her kart okumasında yerel ağdaki PC uygulamanıza HTTP isteği atar. Bu doküman, PC uygulamasının uyması gereken istek/yanıt formatını tanımlar. Dil/framework fark etmez (Flask, Express, .NET, vb.) — tek şart burada tanımlanan HTTP sözleşmesine uymak.

ESP32 tarafı `api_client.cpp` / `api_client.h` içinde uygulanmıştır.

> Sözleşme v3'te tanımlandı; **v4 ve v5'te değişmedi**, mevcut PC uygulaması olduğu gibi çalışır. v4'te TFT ekran kaldırıldı, geri bildirim iki LED ve hoparlörle verilir (bkz. [`README.md`](README.md)). v5'te sunucu adresi ve API anahtarı kaynak koddan çıktı: cihazın kurulum portalından girilir ve cihazda (NVS) saklanır.

## Sorumluluk Dağılımı

v2'de SD kartta tutulan aşağıdaki iş mantığının tamamı artık **PC uygulamasının** sorumluluğunda:

- Personel listesi (kart UID ↔ isim ↔ doğum tarihi eşleşmesi)
- Yetkisiz / işten çıkarılmış kişi kontrolü
- Günlük giriş/çıkış sayacı (bir personelin bugün kaçıncı okutması — tek=giriş, çift=çıkış)
- Doğum günü kontrolü (bugünün tarihi personelin doğum gününe denk geliyor mu)
- Kayıtların kalıcı olarak tutulması (veritabanı, dosya, vb.)

ESP32 hiçbir veri saklamaz; sadece kart okur, PC'ye sorar, sonucu LED ve sesle bildirir.

## Taşıma (HTTP / HTTPS)

ESP32 hem `http://` hem `https://` ile çalışır; protokol kurulum portalında girilen sunucu adresinin şemasına bakılarak otomatik seçilir, başka hiçbir yer değişmez.

**Yerel ağda düz `http://` önerilir.** ESP32'de RSA-2048 TLS el sıkışması 1.5–3 saniye sürer (PC'de ~20 ms) ve her istekte sıfırdan yapılır; bu hem aralıklı zaman aşımlarına hem de heap parçalanmasına yol açar. Düz HTTP'de aynı istek ~5 ms sürer.

`https://` kullanılırsa sertifika **doğrulanmaz** (`setInsecure()`) — kimlik doğrulama her iki durumda da aşağıdaki API anahtarıyla yapılır.

## Kimlik Doğrulama

Her istekte şu header gönderilir:

```
X-API-Key: <kurulum portalında girilen API anahtarı>
```

PC uygulaması bu değeri kontrol etmeli, eşleşmiyorsa `401` dönmelidir (ESP32 bunu genel bağlantı hatası olarak yorumlar — bkz. "Hata Davranışı").

## `GET /api/v1/health`

Canlılık kontrolü. ESP32 bunu WiFi'ye bağlıyken periyodik olarak (`HEALTH_INTERVAL_MS`, varsayılan 30 saniye) ve açılışta bir kez çağırır. Başarısız olursa cihaz bekleme durumunu "sunucu yok"a çevirir ve kırmızı LED'i 2'şerli gruplar hâlinde yanıp söndürmeye başlar.

Başarılı bir `/scan` isteği sayacı sıfırlar — okuma sunucunun ayakta olduğunu zaten kanıtladığı için hemen ardından ayrıca yoklama yapılmaz.

**Yanıt:** Herhangi bir gövde ile `200 OK`. Gövde içeriği ESP32 tarafından okunmaz/kullanılmaz.

## `POST /api/v1/scan`

Her RFID kart okumasında çağrılır. (v3'teki "admin kartı" istisnası v4'te kaldırıldı — IP'yi gösterecek ekran kalmadığı için o kartlar da normal personel kartı gibi buraya sorulur.)

**İstek:**

```json
{
  "uid": "A1B2C3D4",
  "timestamp": "2026-07-31T14:23:11+03:00"
}
```

- `uid`: Büyük harf hex string, RFID kartın UID'si
- `timestamp`: ESP32'nin NTP ile senkronize saatinden, ISO 8601, sabit `+03:00` (Türkiye, DST yok)

**Yanıt — `200 OK`, üç olası `status` değeri:**

Bilinen ve yetkili personel:
```json
{
  "status": "ok",
  "name": "Ahmet Yılmaz",
  "action": "giris",
  "birthday": false
}
```
- `name`: Personelin adı (Türkçe karakterler UTF-8 olarak gönderilebilir — ESP32 seri port çıktısı için ASCII'ye çevirir). v4'te ekran olmadığı için isim yalnızca seri monitörde görünür; LED/ses geri bildirimi isme bağlı değildir
- `action`: `"giris"` veya `"cikis"` — bu personelin bugünkü kaçıncı okutması olduğuna göre PC belirler (tek=giriş, çift=çıkış). ESP32 giriş için yeşili sabit yakar, çıkış için 2 kez yakıp söndürür
- `birthday`: `true` ise ESP32 doğum günü kutlaması yapar (yeşil 6 flaş + kutlama melodisi) ve giriş/çıkış geri bildiriminin yerini alır

Bilinen ama yetkisi olmayan (işten çıkarılmış) personel:
```json
{ "status": "unauthorized", "name": "Ahmet Yılmaz" }
```

Sistemde kayıtlı olmayan kart:
```json
{ "status": "unknown" }
```

**Önemli:** Bu üç durum da HTTP `200` ile döner — bunlar iş mantığı sonuçlarıdır, hata değildir. HTTP hata kodları (4xx/5xx) sadece gerçek sunucu/istek hatalarında kullanılmalı.

## Hata Davranışı

Bir isteğin üç aşaması ayrı ayrı sınırlanır (`config.h`):

| Aşama | Sabit | Varsayılan |
|---|---|---|
| TCP bağlantı | `API_CONNECT_TIMEOUT_MS` | 4000 ms |
| Yanıt okuma | `API_TIMEOUT_MS` | 6000 ms |
| TLS el sıkışma (yalnız `https://`) | `API_HANDSHAKE_TIMEOUT_S` | 8 **saniye** |

ESP32, `/api/v1/scan` isteği için `200` dışında bir kod alırsa veya zaman aşımına uğrarsa **kırmızı LED'i 3 kez yakıp söndürür**, hata sesi çalar ve **o okumayı kaydetmez**. Bu durumda yeşil LED kesinlikle yanmaz — cihazda yeşil yalnızca kabul edilmiş bir okuma demektir.

### Yeniden deneme ve mükerrer kayıt

ESP32, `/scan` isteğini **yalnızca sunucuya hiç ulaşmadığı kesin olan** hatalarda bir kez tekrar dener (bağlantı kurulamadı / header gönderilemedi / bağlantı yok). Yanıt okuma zaman aşımı veya bağlantının kopması durumunda **tekrar denemez**, çünkü sunucu isteği işlemiş olabilir ve tekrar göndermek personele ikinci bir giriş/çıkış kaydı yazdırır.

> PC uygulaması ileride aynı isteği iki kez işlememe (idempotency) desteği eklerse — örneğin istek gövdesine bir `request_id` alanı — bu kısıt kaldırılıp her hatada tekrar denenebilir. Şu anki sözleşmede böyle bir alan yoktur.

Sunucu çevrimdışıyken yapılan okumalar kalıcı olarak kaybolur; ESP32 tarafında tampon yoktur (bilinçli tasarım kararı). v4'te kullanıcı bu durumu bekleme desenindeki kırmızı çift flaştan anlar — yani kart okutmadan önce sunucunun kapalı olduğu görülebilir.

## Örnek Akış

1. Personel kartını okutur
2. ESP32 → `POST /api/v1/scan {"uid":"A1B2C3D4","timestamp":"..."}`
3. PC: UID'yi personel tablosunda arar → bulundu, yetkili → bugünkü kayıt sayısını kontrol eder (örn. bu 1. okuma) → yeni bir giriş kaydı oluşturur → `{"status":"ok","name":"Ahmet Yılmaz","action":"giris","birthday":false}` döner
4. ESP32 yeşil LED'i 1,2 saniye yakar, "doğru" sesini çalar ve seri porta "Hos geldiniz: Ahmet Yilmaz" yazar
