// ============================================================
//  webserver.cpp  —  Web Sunucu + REST API Implementasyonu
// ============================================================
#include <WebServer.h>
#include "web_server.h"

// WebServer nesnesi — yalnızca bu dosya görür
static WebServer server(WEB_SERVER_PORT);

// ============================================================
//  setupWeb()  —  Tüm route tanımları ve sunucu başlatma
// ============================================================
void setupWeb() {
  server.onNotFound([]() {
    addCORS();
    server.send(404, "text/plain", "Not found");
  });

  // Statik dosyalar (SD karttan stream)
  server.on("/",           HTTP_GET, handleGetIndex);
  server.on("/index.html", HTTP_GET, handleGetIndex);
  server.on("/app.js",     HTTP_GET, handleGetAppJS);
  server.on("/app.css",    HTTP_GET, handleGetAppCSS);

  // Yeni API preflight (OPTIONS)
  const char* apiRoutes[] = {
    "/api/login", "/api/personeller", "/api/gunluk", "/api/aylik",
    "/api/dosyalar", "/api/personel_ekle", "/api/personel_sil",
    "/api/silindi_geri", "/api/personel_duzenle", "/api/kayit_duzenle", "/api/log"
  };
  for (auto r : apiRoutes) server.on(r, HTTP_OPTIONS, handleOptions);

  // Yeni API — GET
  server.on("/api/personeller", HTTP_GET,  handleApiPersoneller);
  server.on("/api/gunluk",      HTTP_GET,  handleApiGunluk);
  server.on("/api/aylik",       HTTP_GET,  handleApiAylik);
  server.on("/api/dosyalar",    HTTP_GET,  handleApiDosyalar);
  server.on("/api/log",         HTTP_GET,  handleApiLog);

  // Yeni API — POST
  server.on("/api/login",          HTTP_POST, handleApiLogin);
  server.on("/api/personel_ekle",    HTTP_POST, handleApiPersonelEkle);
  server.on("/api/personel_sil",     HTTP_POST, handleApiPersonelSil);
  server.on("/api/silindi_geri",     HTTP_POST, handleApiSilindiGeri);
  server.on("/api/personel_duzenle", HTTP_POST, handleApiPersonelDuzenle);
  server.on("/api/kayit_duzenle",    HTTP_POST, handleApiKayitDuzenle);

  // Edit meta
  server.on("/api/edit_meta", HTTP_OPTIONS, handleOptions);
  server.on("/api/edit_meta", HTTP_GET,  handleApiEditMetaGet);
  server.on("/api/edit_meta", HTTP_POST, handleApiEditMetaPost);

  // Eski endpoint'ler (geriye uyumluluk)
  server.on("/personeller",       HTTP_OPTIONS, handleOptions);
  server.on("/dosya_listesi",     HTTP_OPTIONS, handleOptions);
  server.on("/dosya_icerik",      HTTP_OPTIONS, handleOptions);
  server.on("/upload",            HTTP_OPTIONS, handleOptions);
  server.on("/personeller",       HTTP_GET,  handleGetPersoneller);
  server.on("/dosya_listesi",     HTTP_GET,  handleGetDosyaListesi);
  server.on("/dosya_icerik",      HTTP_GET,  handleGetDosyaIcerik);
  server.on("/silindi",           HTTP_GET,  handleGetSilindi);
  server.on("/upload",            HTTP_POST, handlePostUpload);
  server.on("/personeller_yaz",   HTTP_POST, handlePostPersonellerYaz);
  server.on("/silindi_yaz",       HTTP_POST, handlePostSilindiYaz);

  server.begin();
  Serial.println("HTTP server started on port " + String(WEB_SERVER_PORT));
}

// ============================================================
//  handleWebServer()  —  loop içinde çağrılır
// ============================================================
void handleWebServer() {
  server.handleClient();
}

// ============================================================
//  CORS
// ============================================================
void addCORS() {
  server.sendHeader("Access-Control-Allow-Origin",  "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET,POST,OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "Content-Type");
}

void handleOptions() {
  addCORS();
  server.send(204);
}

// ============================================================
//  Statik dosyalar — SD karttan stream
// ============================================================
void serveStaticFile(const String &fpath, const String &mime) {
  if (!sdCardAvailable || !sdBeginForSPI()) {
    server.send(503, "text/plain", "SD kart hazir degil"); return;
  }
  File f = SD.open(fpath, FILE_READ);
  if (!f) { sdEndForSPI(); server.send(404, "text/plain", "Dosya yok: " + fpath); return; }
  server.streamFile(f, mime);
  f.close();
  sdEndForSPI();
}

void handleGetIndex()  { serveStaticFile("/index.html", "text/html; charset=utf-8"); }
void handleGetAppJS()  { serveStaticFile("/app.js",  "application/javascript; charset=utf-8"); }
void handleGetAppCSS() { serveStaticFile("/app.css", "text/css; charset=utf-8"); }

// ============================================================
//  Eski endpoint'ler (geriye uyumluluk)
// ============================================================
void handleGetPersoneller() {
  addCORS();
  if (!sdCardAvailable || !sdBeginForSPI()) { server.send(200, "text/plain", ""); return; }
  File f = SD.open("/Personeller.txt", FILE_READ);
  if (!f) { sdEndForSPI(); server.send(200, "text/plain; charset=utf-8", ""); return; }
  server.streamFile(f, "text/plain; charset=utf-8");
  f.close(); sdEndForSPI();
}

void handleGetDosyaListesi() {
  addCORS();
  String out = "[";
  if (sdCardAvailable && sdBeginForSPI()) {
    if (SD.exists("/kayitlar")) {
      File dir = SD.open("/kayitlar");
      if (dir) {
        bool first = true;
        while (true) {
          File e = dir.openNextFile(); if (!e) break;
          if (!e.isDirectory()) {
            if (!first) out += ","; first = false;
            String full = String(e.name());
            String base = full.startsWith("/kayitlar/") ? full.substring(10) : full;
            out += '"' + jsonEscape(base) + '"';
          }
          e.close();
        }
        dir.close();
      }
    }
    sdEndForSPI();
  }
  out += "]";
  server.send(200, "application/json; charset=utf-8", out);
}

void handleGetDosyaIcerik() {
  addCORS();
  if (!server.hasArg("dosya")) { server.send(400, "text/plain", "dosya parametresi gerekli"); return; }
  String name = server.arg("dosya");
  if (!isSafeFilename(name)) { server.send(400, "text/plain", "gecersiz dosya"); return; }
  String path = String("/kayitlar/") + name;
  if (!sdCardAvailable || !sdBeginForSPI()) { server.send(404, "text/plain", "yok"); return; }
  File f = SD.open(path, FILE_READ);
  if (!f) { sdEndForSPI(); server.send(404, "text/plain", "yok"); return; }
  server.streamFile(f, "text/plain; charset=utf-8");
  f.close(); sdEndForSPI();
}

void handlePostUpload() {
  addCORS();
  String body = server.arg("plain");
  if (body.length() == 0) { server.send(400, "text/plain", "bos"); return; }
  if (body.length() > 10000) { server.send(413, "text/plain", ">10KB"); return; }
  String check = body; check.toLowerCase();
  if (check.indexOf("<script") >= 0 || check.indexOf("<?php") >= 0) { server.send(400, "text/plain", "yasakli icerik"); return; }
  if (!sdCardAvailable || !sdBeginForSPI()) { server.send(500, "text/plain", "sd yok"); return; }
  File f = SD.open("/Personeller.txt", FILE_APPEND);
  if (!f) f = SD.open("/Personeller.txt", FILE_WRITE);
  if (!f) { sdEndForSPI(); server.send(500, "text/plain", "yazma hatasi"); return; }
  if (body.length() && body[body.length()-1] != '\n') body += '\n';
  f.print(body); f.flush(); f.close(); sdEndForSPI();
  server.send(200, "text/plain", "OK");
}

void handleGetSilindi() {
  addCORS();
  if (!sdCardAvailable || !sdBeginForSPI()) { server.send(200, "text/plain", ""); return; }
  File f = SD.open("/Silindi.txt", FILE_READ);
  if (!f) { sdEndForSPI(); server.send(200, "text/plain; charset=utf-8", ""); return; }
  server.streamFile(f, "text/plain; charset=utf-8");
  f.close(); sdEndForSPI();
}

void handlePostPersonellerYaz() {
  addCORS();
  String body = server.arg("plain");
  if (body.length() > 20000) { server.send(413, "text/plain", ">20KB"); return; }
  String check = body; check.toLowerCase();
  if (check.indexOf("<script") >= 0 || check.indexOf("<?php") >= 0) { server.send(400, "text/plain", "yasakli"); return; }
  if (!sdCardAvailable || !sdBeginForSPI()) { server.send(500, "text/plain", "sd yok"); return; }
  File f = SD.open("/Personeller.txt", FILE_WRITE);
  if (!f) { sdEndForSPI(); server.send(500, "text/plain", "yazma hatasi"); return; }
  f.print(body); f.flush(); f.close(); sdEndForSPI();
  server.send(200, "text/plain", "OK");
}

void handlePostSilindiYaz() {
  addCORS();
  String body = server.arg("plain");
  if (body.length() > 5000) { server.send(413, "text/plain", ">5KB"); return; }
  if (!sdCardAvailable || !sdBeginForSPI()) { server.send(500, "text/plain", "sd yok"); return; }
  File f = SD.open("/Silindi.txt", FILE_WRITE);
  if (!f) { sdEndForSPI(); server.send(500, "text/plain", "yazma hatasi"); return; }
  f.print(body); f.flush(); f.close(); sdEndForSPI();
  server.send(200, "text/plain", "OK");
}

// ============================================================
//  Auth / Token
// ============================================================
void sysLog(const String &msg) {
  Serial.println("[LOG] " + msg);
  if (!sdCardAvailable || !sdBeginForSPI()) return;
  File f = SD.open("/system.log", FILE_APPEND);
  if (f) {
    tm ti{}; char buf[22] = "";
    if (getLocalTime(&ti, 100)) strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S ", &ti);
    f.print(buf); f.println(msg); f.flush(); f.close();
  }
  sdEndForSPI();
}

bool checkAuth() {
  if (authToken.length() == 0) return false;
  // millis() 49.7 günde taşar: (millis() - issuedAt) unsigned fark her zaman doğru çalışır
  if ((millis() - tokenIssuedAt) > TOKEN_VALIDITY_MS) { authToken = ""; return false; }
  String t = server.hasArg("t") ? server.arg("t") : "";
  return (t == authToken);
}

void sendUnauth() {
  addCORS();
  server.send(401, "application/json", "{\"error\":\"Yetkisiz. Giris yapiniz.\"}");
}

String generateToken() {
  randomSeed(micros() ^ (unsigned long)millis());
  const char chars[] = "abcdefghijklmnopqrstuvwxyz0123456789";
  String t = "";
  for (int i = 0; i < 20; i++) t += chars[random(36)];
  return t;
}

// ============================================================
//  API: LOGIN
// ============================================================
void handleApiLogin() {
  addCORS();
  // overflow-safe loginBlock kontrolü
  if ((millis() - loginBlockAt) < LOGIN_BLOCK_MS) {
    long rem = (long)(LOGIN_BLOCK_MS - (millis() - loginBlockAt)) / 1000 + 1;
    server.send(429, "application/json", "{\"error\":\"" + String(rem) + " saniye bekleyin.\"}");
    return;
  }
  String body = server.arg("plain");
  String pin  = "";
  int idx = body.indexOf("\"pin\"");
  if (idx >= 0) {
    int s = body.indexOf('"', idx + 5);
    if (s >= 0) { int e = body.indexOf('"', s + 1); if (e > s) pin = body.substring(s + 1, e); }
  }
  if (pin == String(PIN_CODE)) {
    loginFails    = 0;
    authToken     = generateToken();
    tokenIssuedAt = millis();   // overflow-safe: süre checkAuth'ta (millis()-tokenIssuedAt) ile ölçülür
    sysLog("Basarili giris");
    server.send(200, "application/json", "{\"token\":\"" + authToken + "\"}");
  } else {
    loginFails++;
    sysLog("Yanlis PIN denemesi (" + String(loginFails) + ")");
    if (loginFails >= LOGIN_MAX_ATTEMPTS) {
      loginBlockAt = millis(); loginFails = 0;   // overflow-safe blok başlangıcı
    }
    server.send(401, "application/json", "{\"error\":\"Yanlis PIN\"}");
  }
}

// ============================================================
//  API: PERSONELLER  (chunked streaming)
// ============================================================
void handleApiPersoneller() {
  addCORS();
  if (!checkAuth()) { sendUnauth(); return; }
  if (!sdCardAvailable || !sdBeginForSPI()) {
    server.send(503, "application/json", "{\"error\":\"SD yok\"}"); return;
  }

  // Silindi listesi
  static char sUIDs[20][10]; int sCount = 0;
  File sf = SD.open("/Silindi.txt", FILE_READ);
  if (sf) {
    while (sf.available() && sCount < 20) {
      String l = sf.readStringUntil('\n'); l.trim(); l.toUpperCase();
      if (l.length() > 0 && l.length() < 10) l.toCharArray(sUIDs[sCount++], 10);
    }
    sf.close();
  }

  File pf = SD.open("/Personeller.txt", FILE_READ);
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "application/json; charset=utf-8", "");
  server.sendContent("[");
  bool first = true;
  if (pf) {
    while (pf.available()) {
      String line = pf.readStringUntil('\n'); line.trim(); if (!line.length()) continue;
      String ll = line; ll.toLowerCase(); if (ll.startsWith("id,")) continue;
      int c1 = line.indexOf(','); if (c1 < 0) continue;
      int c2 = line.indexOf(',', c1 + 1);
      String uid = line.substring(0, c1); uid.trim(); uid.toUpperCase();
      String ad  = (c2 > c1) ? line.substring(c1+1, c2) : line.substring(c1+1); ad.trim();
      String dob = (c2 > c1) ? line.substring(c2+1) : ""; dob.trim();
      bool isSil = false;
      for (int i = 0; i < sCount; i++) if (uid.equals(sUIDs[i])) { isSil = true; break; }
      String chunk = String(first ? "" : ",") +
        "{\"uid\":\"" + uid + "\",\"ad\":\"" + jsonEscape(ad) +
        "\",\"dogum\":\"" + jsonEscape(dob) +
        "\",\"silindi\":" + (isSil ? "true" : "false") + "}";
      server.sendContent(chunk);
      first = false;
    }
    pf.close();
  }
  sdEndForSPI();
  server.sendContent("]");
}

// ============================================================
//  API: GUNLUK  (belirli gün kart geçişleri)
// ============================================================
void handleApiGunluk() {
  addCORS();
  if (!checkAuth()) { sendUnauth(); return; }
  String tarih = server.hasArg("tarih") ? server.arg("tarih") : "";
  if (tarih.length() != 10) {
    server.send(400, "application/json", "{\"error\":\"tarih=YYYY-MM-DD gerekli\"}"); return;
  }
  if (!sdCardAvailable || !sdBeginForSPI()) {
    server.send(503, "application/json", "{\"error\":\"SD yok\"}"); return;
  }

  static char pUID[32][10]; static char pAd[32][40]; int pc = 0;
  File pf = SD.open("/Personeller.txt", FILE_READ);
  if (pf) {
    while (pf.available() && pc < 32) {
      String line = pf.readStringUntil('\n'); line.trim(); if (!line.length()) continue;
      String ll = line; ll.toLowerCase(); if (ll.startsWith("id,")) continue;
      int c1 = line.indexOf(','); if (c1 < 0) continue;
      int c2 = line.indexOf(',', c1 + 1);
      String u = line.substring(0, c1); u.trim(); u.toUpperCase();
      String a = (c2 > c1) ? line.substring(c1+1, c2) : line.substring(c1+1); a.trim();
      u.toCharArray(pUID[pc], 10); a.toCharArray(pAd[pc], 40); pc++;
    }
    pf.close();
  }

  static char rUID[64][10]; static char rDT[64][20]; int rc = 0;
  File df = SD.open("/kayitlar/" + tarih + ".txt", FILE_READ);
  if (df) {
    while (df.available() && rc < 64) {
      String line = df.readStringUntil('\n'); line.trim(); if (!line.length()) continue;
      int comma = line.indexOf(','); if (comma < 0) continue;
      String u = line.substring(0, comma); u.toUpperCase();
      String d = line.substring(comma + 1); d.trim();
      u.toCharArray(rUID[rc], 10); d.toCharArray(rDT[rc], 20); rc++;
    }
    df.close();
  }
  sdEndForSPI();

  static char uids[32][10]; int uc = 0;
  for (int i = 0; i < rc; i++) {
    bool found = false;
    for (int j = 0; j < uc; j++) if (strcmp(uids[j], rUID[i]) == 0) { found = true; break; }
    if (!found && uc < 32) { strncpy(uids[uc], rUID[i], 9); uids[uc][9] = '\0'; uc++; }
  }

  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "application/json; charset=utf-8", "");
  server.sendContent("{\"tarih\":\"" + tarih + "\",\"kisiler\":[");
  for (int u = 0; u < uc; u++) {
    String uid = String(uids[u]);
    String ad  = uid;
    for (int p = 0; p < pc; p++) if (uid.equals(pUID[p])) { ad = String(pAd[p]); break; }
    server.sendContent(String(u > 0 ? "," : "") +
      "{\"uid\":\"" + uid + "\",\"ad\":\"" + jsonEscape(ad) + "\",\"kayitlar\":[");
    bool first = true;
    for (int r = 0; r < rc; r++) {
      if (strcmp(rUID[r], uids[u]) == 0) {
        server.sendContent(String(first ? "" : ",") + "\"" + String(rDT[r]) + "\"");
        first = false;
      }
    }
    server.sendContent("]}");
  }
  server.sendContent("]}");
}

// ============================================================
//  API: AYLIK  (bir kişinin seçili aydaki tüm günleri)
//  GET /api/aylik?uid=XXXX&ay=YYYY-MM
// ============================================================
void handleApiAylik() {
  addCORS();
  if (!checkAuth()) { sendUnauth(); return; }
  String uid = server.hasArg("uid") ? server.arg("uid") : "";
  String ay  = server.hasArg("ay")  ? server.arg("ay")  : "";
  uid.toUpperCase();
  if (!uid.length() || ay.length() != 7) {
    server.send(400, "application/json", "{\"error\":\"uid ve ay=YYYY-MM gerekli\"}"); return;
  }
  if (!sdCardAvailable || !sdBeginForSPI()) {
    server.send(503, "application/json", "{\"error\":\"SD yok\"}"); return;
  }

  // Personel adını bul
  String ad = uid;
  File pf = SD.open("/Personeller.txt", FILE_READ);
  if (pf) {
    while (pf.available()) {
      String line = pf.readStringUntil('\n'); line.trim();
      if (!line.length()) continue;
      int c1 = line.indexOf(','); if (c1 < 0) continue;
      String lid = line.substring(0, c1); lid.trim(); lid.toUpperCase();
      if (lid == uid) {
        int c2 = line.indexOf(',', c1+1);
        ad = (c2 > c1) ? line.substring(c1+1, c2) : line.substring(c1+1);
        ad.trim(); break;
      }
    }
    pf.close();
  }
  sdEndForSPI();

  // Ay'daki gün sayısını belirle (basit hesap — artık yıl dahil)
  int yil = ay.substring(0, 4).toInt();
  int mon = ay.substring(5, 7).toInt();
  int gunSay = 31;
  if (mon == 4 || mon == 6 || mon == 9 || mon == 11) gunSay = 30;
  else if (mon == 2) gunSay = (yil % 4 == 0 && (yil % 100 != 0 || yil % 400 == 0)) ? 29 : 28;

  // Chunked JSON gönder
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "application/json; charset=utf-8", "");
  server.sendContent("{\"uid\":\"" + uid + "\",\"ad\":\"" + jsonEscape(ad) +
                     "\",\"ay\":\"" + ay + "\",\"gunler\":[");

  for (int g = 1; g <= gunSay; g++) {
    char tarih[12];
    snprintf(tarih, sizeof(tarih), "%04d-%02d-%02d", yil, mon, g);
    String tarihStr = String(tarih);

    if (g > 1) server.sendContent(",");
    server.sendContent("{\"tarih\":\"" + tarihStr + "\",\"kayitlar\":[");

    if (!sdBeginForSPI()) { server.sendContent("]}"); continue; }
    File df = SD.open("/kayitlar/" + tarihStr + ".txt", FILE_READ);
    if (df) {
      bool firstRec = true;
      while (df.available()) {
        String line = df.readStringUntil('\n'); line.trim(); if (!line.length()) continue;
        int comma = line.indexOf(','); if (comma < 0) continue;
        String lu = line.substring(0, comma); lu.trim(); lu.toUpperCase();
        if (lu != uid) continue;
        String dt = line.substring(comma + 1); dt.trim();
        server.sendContent(String(firstRec ? "" : ",") + "\"" + jsonEscape(dt) + "\"");
        firstRec = false;
      }
      df.close();
    }
    sdEndForSPI();
    server.sendContent("]}");
  }
  server.sendContent("]}");
}
//  API: DOSYALAR  (kayıt dosyası listesi)
// ============================================================
void handleApiDosyalar() {
  addCORS();
  if (!checkAuth()) { sendUnauth(); return; }
  String ay = server.hasArg("ay") ? server.arg("ay") : "";
  if (!sdCardAvailable || !sdBeginForSPI()) {
    server.send(503, "application/json", "{\"error\":\"SD yok\"}"); return;
  }
  String json = "["; bool first = true;
  if (SD.exists("/kayitlar")) {
    File dir = SD.open("/kayitlar");
    if (dir) {
      while (true) {
        File e = dir.openNextFile(); if (!e) break;
        if (!e.isDirectory()) {
          String name = String(e.name());
          int slash = name.lastIndexOf('/'); if (slash >= 0) name = name.substring(slash + 1);
          if (ay.length() == 0 || name.startsWith(ay)) {
            if (!first) json += ","; first = false;
            json += "\"" + jsonEscape(name) + "\"";
          }
        }
        e.close();
      }
      dir.close();
    }
  }
  sdEndForSPI();
  json += "]";
  server.send(200, "application/json; charset=utf-8", json);
}

// ============================================================
//  API: PERSONEL EKLE
// ============================================================
void handleApiPersonelEkle() {
  addCORS();
  if (!checkAuth()) { sendUnauth(); return; }
  String body = server.arg("plain"); body.trim();
  if (!body.length()) { server.send(400, "application/json", "{\"error\":\"Bos\"}"); return; }
  if (!sdCardAvailable || !sdBeginForSPI()) {
    server.send(503, "application/json", "{\"error\":\"SD yok\"}"); return;
  }
  File f = SD.open("/Personeller.txt", FILE_APPEND);
  if (!f) f = SD.open("/Personeller.txt", FILE_WRITE);
  if (!f) { sdEndForSPI(); server.send(500, "application/json", "{\"error\":\"Yazma hatasi\"}"); return; }
  if (body[body.length()-1] != '\n') body += '\n';
  f.print(body); f.flush(); f.close(); sdEndForSPI();
  sysLog("Personel eklendi: " + body.substring(0, body.indexOf(',')));
  server.send(200, "application/json", "{\"ok\":true}");
}

// ============================================================
//  API: PERSONEL SIL  (soft delete — Silindi.txt'e ekler)
// ============================================================
void handleApiPersonelSil() {
  addCORS();
  if (!checkAuth()) { sendUnauth(); return; }
  String uid = server.arg("plain"); uid.trim(); uid.toUpperCase();
  if (!uid.length()) { server.send(400, "application/json", "{\"error\":\"UID gerekli\"}"); return; }
  if (!sdCardAvailable || !sdBeginForSPI()) {
    server.send(503, "application/json", "{\"error\":\"SD yok\"}"); return;
  }
  String content = "";
  File sf = SD.open("/Silindi.txt", FILE_READ);
  if (sf) {
    while (sf.available()) {
      String l = sf.readStringUntil('\n'); l.trim(); l.toUpperCase();
      if (l == uid) { sf.close(); sdEndForSPI(); server.send(200, "application/json", "{\"ok\":true}"); return; }
      if (l.length()) content += l + "\n";
    }
    sf.close();
  }
  content += uid + "\n";
  File wf = SD.open("/Silindi.txt", FILE_WRITE);
  if (!wf) { sdEndForSPI(); server.send(500, "application/json", "{\"error\":\"Yazma hatasi\"}"); return; }
  wf.print(content); wf.flush(); wf.close(); sdEndForSPI();
  sysLog("Personel silindi: " + uid);
  server.send(200, "application/json", "{\"ok\":true}");
}

// ============================================================
//  API: SİLİNDİ GERİ AL
// ============================================================
void handleApiSilindiGeri() {
  addCORS();
  if (!checkAuth()) { sendUnauth(); return; }
  String uid = server.arg("plain"); uid.trim(); uid.toUpperCase();
  if (!uid.length()) { server.send(400, "application/json", "{\"error\":\"UID gerekli\"}"); return; }
  if (!sdCardAvailable || !sdBeginForSPI()) {
    server.send(503, "application/json", "{\"error\":\"SD yok\"}"); return;
  }
  String content = "";
  File sf = SD.open("/Silindi.txt", FILE_READ);
  if (sf) {
    while (sf.available()) {
      String l = sf.readStringUntil('\n'); l.trim(); l.toUpperCase();
      if (l != uid && l.length()) content += l + "\n";
    }
    sf.close();
  }
  File wf = SD.open("/Silindi.txt", FILE_WRITE);
  if (!wf) { sdEndForSPI(); server.send(500, "application/json", "{\"error\":\"Yazma hatasi\"}"); return; }
  wf.print(content); wf.flush(); wf.close(); sdEndForSPI();
  sysLog("Personel geri alindi: " + uid);
  server.send(200, "application/json", "{\"ok\":true}");
}

// ============================================================
//  API: PERSONEL DÜZENLE
//  Body: UID\nYeniAd\nYeniDogum  (dogum opsiyonel)
// ============================================================
void handleApiPersonelDuzenle() {
  addCORS();
  if (!checkAuth()) { sendUnauth(); return; }
  String body = server.arg("plain"); body.trim();
  if (!body.length()) { server.send(400, "application/json", "{\"error\":\"Bos\"}"); return; }

  int nl1 = body.indexOf('\n');
  if (nl1 < 0) { server.send(400, "application/json", "{\"error\":\"Format hatasi\"}"); return; }
  String uid  = body.substring(0, nl1); uid.trim(); uid.toUpperCase();
  String rest = body.substring(nl1 + 1); rest.trim();
  if (!uid.length() || !rest.length()) {
    server.send(400, "application/json", "{\"error\":\"UID veya ad bos\"}"); return;
  }

  int nl2 = rest.indexOf('\n');
  String yeniAd    = (nl2 >= 0) ? rest.substring(0, nl2) : rest; yeniAd.trim();
  String yeniDogum = (nl2 >= 0) ? rest.substring(nl2 + 1) : ""; yeniDogum.trim();
  String yeniSatir = uid + "," + yeniAd;
  if (yeniDogum.length()) yeniSatir += "," + yeniDogum;
  yeniSatir += "\n";

  if (!sdCardAvailable || !sdBeginForSPI()) {
    server.send(503, "application/json", "{\"error\":\"SD yok\"}"); return;
  }

  String content = "";
  bool bulundu = false;
  File rf = SD.open("/Personeller.txt", FILE_READ);
  if (rf) {
    while (rf.available()) {
      String l = rf.readStringUntil('\n'); l.trim();
      if (!l.length()) continue;
      String lu = l; lu.toUpperCase();
      if (lu.startsWith(uid + ",")) {
        content += yeniSatir;
        bulundu = true;
      } else {
        content += l + "\n";
      }
    }
    rf.close();
  }
  sdEndForSPI();

  if (!bulundu) { server.send(404, "application/json", "{\"error\":\"Personel bulunamadi\"}"); return; }

  if (!sdBeginForSPI()) { server.send(503, "application/json", "{\"error\":\"SD yok\"}"); return; }
  File wf = SD.open("/Personeller.txt", FILE_WRITE);
  if (!wf) { sdEndForSPI(); server.send(500, "application/json", "{\"error\":\"Yazma hatasi\"}"); return; }
  wf.print(content); wf.flush(); wf.close(); sdEndForSPI();
  sysLog("Personel duzenlendi: " + uid + " -> " + yeniAd);
  server.send(200, "application/json", "{\"ok\":true}");
}

// ============================================================
//  API: KAYIT DÜZENLE
//  Body: YYYY-MM-DD\nUID\nYYYY-MM-DD HH:MM:SS\n...
// ============================================================
void handleApiKayitDuzenle() {
  addCORS();
  if (!checkAuth()) { sendUnauth(); return; }
  String body = server.arg("plain");
  int pos = 0;
  auto nextLine = [&]() -> String {
    int nl = body.indexOf('\n', pos);
    String line = (nl < 0) ? body.substring(pos) : body.substring(pos, nl);
    pos = (nl < 0) ? (int)body.length() : nl + 1;
    line.trim(); return line;
  };
  String tarih = nextLine();
  String uid   = nextLine(); uid.toUpperCase();
  if (tarih.length() != 10 || uid.length() < 6) {
    server.send(400, "application/json", "{\"error\":\"Gecersiz format\"}"); return;
  }

  static char nRecs[16][32]; int nrc = 0;
  while (pos < (int)body.length() && nrc < 16) {
    String l = nextLine(); if (l.length() < 10) continue;
    (uid + "," + l).toCharArray(nRecs[nrc++], 32);
  }

  String path = "/kayitlar/" + tarih + ".txt";
  if (!sdCardAvailable || !sdBeginForSPI()) {
    server.send(503, "application/json", "{\"error\":\"SD yok\"}"); return;
  }

  static char kept[80][32]; int kc = 0;
  File rf = SD.open(path, FILE_READ);
  if (rf) {
    while (rf.available() && kc < 80) {
      String line = rf.readStringUntil('\n'); line.trim(); if (!line.length()) continue;
      int comma = line.indexOf(','); if (comma < 0) continue;
      String lu = line.substring(0, comma); lu.toUpperCase();
      if (lu != uid) line.toCharArray(kept[kc++], 32);
    }
    rf.close();
  }
  for (int i = 0; i < nrc && kc < 80; i++) { strncpy(kept[kc], nRecs[i], 31); kept[kc++][31] = '\0'; }

  // Zamana göre sırala (basit bubble sort)
  for (int i = 0; i < kc - 1; i++)
    for (int j = 0; j < kc - i - 1; j++) {
      const char *a = strchr(kept[j],   ','); if (!a) continue; a++;
      const char *b = strchr(kept[j+1], ','); if (!b) continue; b++;
      if (strcmp(a, b) > 0) {
        char tmp[32]; memcpy(tmp, kept[j], 32); memcpy(kept[j], kept[j+1], 32); memcpy(kept[j+1], tmp, 32);
      }
    }

  File wf = SD.open(path, FILE_WRITE);
  if (!wf) { sdEndForSPI(); server.send(500, "application/json", "{\"error\":\"Yazma hatasi\"}"); return; }
  for (int i = 0; i < kc; i++) wf.println(kept[i]);
  wf.flush(); wf.close(); sdEndForSPI();
  sysLog("Kayit duzenlendi: " + tarih + " / " + uid + " (" + String(nrc) + " kayit)");
  server.send(200, "application/json", "{\"ok\":true}");
}

// ============================================================
//  API: LOG  — system.log dosyasını döndür
// ============================================================
void handleApiLog() {
  addCORS();
  if (!checkAuth()) { sendUnauth(); return; }
  if (!sdCardAvailable || !sdBeginForSPI()) { server.send(200, "text/plain", "SD yok"); return; }
  File f = SD.open("/system.log", FILE_READ);
  if (!f) { sdEndForSPI(); server.send(200, "text/plain", "Log bos"); return; }
  server.streamFile(f, "text/plain; charset=utf-8");
  f.close(); sdEndForSPI();
}

// ============================================================
//  API: EDIT META GET  —  /kayitlar/meta/YYYY-MM-DD.txt oku
// ============================================================
void handleApiEditMetaGet() {
  addCORS();
  if (!checkAuth()) { sendUnauth(); return; }
  String tarih = server.hasArg("tarih") ? server.arg("tarih") : "";
  if (tarih.length() != 10) {
    server.send(400, "application/json", "{\"error\":\"tarih=YYYY-MM-DD gerekli\"}"); return;
  }
  String path = "/kayitlar/meta/" + tarih + ".txt";
  if (!sdCardAvailable || !sdBeginForSPI()) {
    server.send(200, "application/json; charset=utf-8", "[]"); return;
  }
  File f = SD.open(path, FILE_READ);
  String json = "[";
  bool first = true;
  if (f) {
    while (f.available()) {
      String l = f.readStringUntil('\n'); l.trim(); l.toUpperCase();
      if (!l.length()) continue;
      if (!first) json += ",";
      json += "\"" + l + "\"";
      first = false;
    }
    f.close();
  }
  sdEndForSPI();
  json += "]";
  server.send(200, "application/json; charset=utf-8", json);
}

// ============================================================
//  API: EDIT META POST  —  Kaydedilen UID'leri yaz
//  Body: YYYY-MM-DD\nUID1\nUID2\n...
// ============================================================
void handleApiEditMetaPost() {
  addCORS();
  if (!checkAuth()) { sendUnauth(); return; }
  String body = server.arg("plain"); body.trim();
  if (!body.length()) {
    server.send(400, "application/json", "{\"error\":\"Bos\"}"); return;
  }
  // İlk satır = tarih
  int nl = body.indexOf('\n');
  String tarih = (nl > 0) ? body.substring(0, nl) : body;
  tarih.trim();
  if (tarih.length() != 10) {
    server.send(400, "application/json", "{\"error\":\"Gecersiz tarih\"}"); return;
  }
  // Kalan satırlar = UID'ler
  String rest = (nl > 0) ? body.substring(nl + 1) : "";

  if (!sdCardAvailable || !sdBeginForSPI()) {
    server.send(503, "application/json", "{\"error\":\"SD yok\"}"); return;
  }
  // Meta klasör yok olabilir (eski SD)
  if (!SD.exists("/kayitlar/meta")) SD.mkdir("/kayitlar/meta");

  String path = "/kayitlar/meta/" + tarih + ".txt";
  File f = SD.open(path, FILE_WRITE);
  if (!f) { sdEndForSPI(); server.send(500, "application/json", "{\"error\":\"Yazma hatasi\"}"); return; }
  // Her UID'yi bir satıra yaz (boş ve kısa satırları atla)
  int pos = 0;
  while (pos < (int)rest.length()) {
    int end = rest.indexOf('\n', pos);
    String uid = (end < 0) ? rest.substring(pos) : rest.substring(pos, end);
    uid.trim(); uid.toUpperCase();
    if (uid.length() >= 4) f.println(uid);
    if (end < 0) break;
    pos = end + 1;
  }
  f.flush(); f.close(); sdEndForSPI();
  sysLog("Edit meta guncellendi: " + tarih);
  server.send(200, "application/json", "{\"ok\":true}");
}

// ============================================================
//  Yardımcılar
// ============================================================
bool isSafeFilename(const String &name) {
  if (!name.endsWith(".txt")) return false;
  for (size_t i = 0; i < name.length(); ++i) {
    char c = name[i];
    if (!((c >= '0' && c <= '9') || c == '-' || c == '.' || c == '_' ||
          (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))) return false;
  }
  return true;
}

String jsonEscape(const String &s) {
  String o; o.reserve(s.length() + 8);
  for (int i = 0; i < (int)s.length(); ++i) {
    char c = s[i];
    if      (c == '"'  || c == '\\') { o += '\\'; o += c; }
    else if (c == '\n')              { o += "\\n"; }
    else if (c == '\r')              { /* atla */ }
    else                             { o += c; }
  }
  return o;
}
