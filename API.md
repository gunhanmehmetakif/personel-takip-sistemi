# PC Uygulaması API Sözleşmesi (v3)

ESP32 (RFID okuyucu), her kart okumasında yerel ağdaki PC uygulamanıza HTTP isteği atar. Bu doküman, PC uygulamasının uyması gereken istek/yanıt formatını tanımlar. Dil/framework fark etmez (Flask, Express, .NET, vb.) — tek şart burada tanımlanan HTTP sözleşmesine uymak.

ESP32 tarafı `api_client.cpp` / `api_client.h` içinde uygulanmıştır.

## Sorumluluk Dağılımı

v2'de SD kartta tutulan aşağıdaki iş mantığının tamamı artık **PC uygulamasının** sorumluluğunda:

- Personel listesi (kart UID ↔ isim ↔ doğum tarihi eşleşmesi)
- Yetkisiz / işten çıkarılmış kişi kontrolü
- Günlük giriş/çıkış sayacı (bir personelin bugün kaçıncı okutması — tek=giriş, çift=çıkış)
- Doğum günü kontrolü (bugünün tarihi personelin doğum gününe denk geliyor mu)
- Kayıtların kalıcı olarak tutulması (veritabanı, dosya, vb.)

ESP32 hiçbir veri saklamaz; sadece kart okur, PC'ye sorar, sonucu ekranda/sesle/LED'le gösterir.

## Kimlik Doğrulama

Her istekte şu header gönderilir:

```
X-API-Key: <config.h içindeki API_KEY>
```

PC uygulaması bu değeri kontrol etmeli, eşleşmiyorsa `401` dönmelidir (ESP32 bunu genel bağlantı hatası olarak yorumlar — bkz. "Hata Davranışı").

## `GET /api/v1/health`

Canlılık kontrolü. ESP32 bunu WiFi'ye bağlıyken periyodik olarak (yaklaşık 20 saniyede bir) ve açılışta bir kez çağırır; sonucu ekrandaki "Sunucu" durum çipinde gösterir.

**Yanıt:** Herhangi bir gövde ile `200 OK`. Gövde içeriği ESP32 tarafından okunmaz/kullanılmaz.

## `POST /api/v1/scan`

Her RFID kart okumasında (admin kartları hariç) çağrılır.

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
- `name`: Personelin adı (Türkçe karakterler UTF-8 olarak gönderilebilir — ESP32 TFT ekran için ASCII'ye çevirir)
- `action`: `"giris"` veya `"cikis"` — bu personelin bugünkü kaçıncı okutması olduğuna göre PC belirler (tek=giriş, çift=çıkış)
- `birthday`: `true` ise ESP32 doğum günü kutlama animasyonu gösterir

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

ESP32, `/api/v1/scan` isteği için:
- `200` dışında bir HTTP kodu alırsa, **veya**
- bağlantı kurulamazsa / zaman aşımına uğrarsa (varsayılan 4 saniye, `config.h`'de `API_TIMEOUT_MS`)

...ekranda **"Sunucuya Ulaşılamıyor"** gösterir, hata sesi çalar ve **o okumayı hiçbir şekilde kaydetmez** (ESP32 tarafında tampon/yeniden deneme yoktur — bilinçli bir tasarım kararı). PC uygulaması çevrimdışıyken yapılan okumalar kalıcı olarak kaybolur.

## Örnek Akış

1. Personel kartını okutur
2. ESP32 → `POST /api/v1/scan {"uid":"A1B2C3D4","timestamp":"..."}`
3. PC: UID'yi personel tablosunda arar → bulundu, yetkili → bugünkü kayıt sayısını kontrol eder (örn. bu 1. okuma) → yeni bir giriş kaydı oluşturur → `{"status":"ok","name":"Ahmet Yılmaz","action":"giris","birthday":false}` döner
4. ESP32 ekranda "Hoş geldiniz / Ahmet Yılmaz" gösterir
