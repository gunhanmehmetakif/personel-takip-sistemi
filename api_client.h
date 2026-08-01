// ============================================================
//  api_client.h  —  PC Uygulaması API İstemcisi — Bildirimler
//  Personel eşleme, yetki kontrolü ve giriş/çıkış sayacı artık
//  PC uygulamasında yapılıyor (bkz. API.md). Bu modül sadece
//  ESP32 <-> PC arasındaki HTTP isteklerini yönetir.
// ============================================================
#ifndef API_CLIENT_H
#define API_CLIENT_H

#include "globals.h"

// POST /api/v1/scan yanıtı
struct ScanResult {
  bool   success;   // HTTP isteği başarıyla tamamlandı mı (2xx)?
  String status;     // "ok" | "unauthorized" | "unknown" (success=false ise anlamsız)
  String name;        // "ok" veya "unauthorized" durumunda dolu
  String action;      // "giris" | "cikis"  (sadece status=="ok")
  bool   birthday;    // bugün doğum günü mü (sadece status=="ok")
};

// Kart okunduğunda çağrılır — PC'ye UID + zaman gönderir, sonucu döner
ScanResult sendScan(const String &uid, const tm &ti);

// GET /api/v1/health — periyodik canlılık kontrolü
bool checkServerHealth();

#endif // API_CLIENT_H
