// ============================================================
//  wifi_helper.h  —  WiFi, NTP ve Tarih/Saat Yardımcıları
// ============================================================
#ifndef WIFI_HELPER_H
#define WIFI_HELPER_H

#include "globals.h"

// setup()'ta bir kez çağrılır: olay dinleyicilerini kurar, bağlanır ve en fazla
// timeoutMs kadar bekler. Bağlantının SÜRDÜRÜLMESİ burada değil — sürücünün
// kendi otomatik yeniden bağlanmasında ve maintainConnectivity()'de.
bool connectWiFi(uint32_t timeoutMs = 15000);

// NTP senkronunu başlatır ve açılışta kısa süre bekler. Senkron arka planda
// (SNTP) devam ettiği için loop'ta beklemeye gerek yoktur.
bool setupTime(uint32_t timeoutMs = 6000);

// loop'tan çağrılır — WiFi/NTP/PC sunucu bağlantısını non-blocking sürdür
void maintainConnectivity();

// Sunucuyla temas kurulduğunda çağrılır — periyodik /health kontrolünü
// HEALTH_INTERVAL_MS kadar öteler. Başarılı bir kart okuması sunucunun
// ayakta olduğunu zaten kanıtlar; ayrıca yoklamak gereksiz istek demektir.
void deferHealthCheck();

// Tarih/saat yardımcısı
String isoTimestamp(const tm &ti);   // "2026-07-31T14:23:11+03:00" — PC API'sine gönderilir

#endif // WIFI_HELPER_H
