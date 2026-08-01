// ============================================================
//  wifi_helper.h  —  WiFi, NTP ve Tarih/Saat Yardımcıları
// ============================================================
#ifndef WIFI_HELPER_H
#define WIFI_HELPER_H

#include "globals.h"
#include "display.h"   // showStatus() için

// WiFi bağlantısı kur (zaman aşımı ms)
bool connectWiFi(uint32_t timeoutMs = 15000);

// NTP senkronu
bool setupTime();

// loop'tan çağrılır — WiFi/NTP/PC sunucu bağlantısını non-blocking sürdür
void maintainConnectivity();

// Tarih/saat yardımcıları
String twoDigits(int v);
String dateYYYYMMDD(const tm &ti);   // "2025-03-22"
String dateDDMMYYYY(const tm &ti);   // "22.03.2025"
String timeHHMM(const tm &ti);       // "08:45"
String isoTimestamp(const tm &ti);   // "2026-07-31T14:23:11+03:00" — PC API'sine gönderilir

#endif // WIFI_HELPER_H
