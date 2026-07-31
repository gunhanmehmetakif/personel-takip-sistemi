// ============================================================
//  webserver.h  —  Web Sunucu ve REST API — Fonksiyon Bildirimleri
// ============================================================
#ifndef LCD_WEBSERVER_H
#define LCD_WEBSERVER_H

#include "globals.h"
#include "sdcard.h"
#include "personnel.h"

// ==================== Web Sunucu Yaşam Döngüsü ====================
void setupWeb();          // setup() içinde çağrılır
void handleWebServer();   // loop() içinde çağrılır

// ==================== CORS ====================
void addCORS();
void handleOptions();

// ==================== Eski Endpoint'ler (geriye uyumluluk) ====================
void handleGetPersoneller();
void handleGetDosyaListesi();
void handleGetDosyaIcerik();
void handlePostUpload();
void handleGetSilindi();
void handlePostPersonellerYaz();
void handlePostSilindiYaz();

// ==================== Statik Dosyalar (SD karttan) ====================
void handleGetIndex();
void handleGetAppJS();
void handleGetAppCSS();
void serveStaticFile(const String &fpath, const String &mime);

// ==================== Auth / Token ====================
void   sysLog(const String &msg);
bool   checkAuth();
void   sendUnauth();
String generateToken();

// ==================== API Endpoint Handler'ları ====================
void handleApiLogin();
void handleApiPersoneller();
void handleApiGunluk();
void handleApiAylik();
void handleApiDosyalar();
void handleApiPersonelEkle();
void handleApiPersonelSil();
void handleApiSilindiGeri();
void handleApiPersonelDuzenle();
void handleApiKayitDuzenle();
void handleApiLog();
void handleApiEditMetaGet();
void handleApiEditMetaPost();

// ==================== Yardımcılar ====================
bool   isSafeFilename(const String &name);
String jsonEscape(const String &s);

#endif // LCD_WEBSERVER_H
