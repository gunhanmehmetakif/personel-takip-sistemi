// ============================================================
//  display.cpp  —  TFT Ekran Modülü Implementasyonu
// ============================================================
#include "display.h"
#include "audio.h"  // birthdayCelebrate sesi için

// ---- İleri bildirim (audio.cpp'den, döngüsel bağımlılık önlemek için) ----
extern void playTone(int frequency, int duration);

// ============================================================
//  drawInterface()  —  Tüm ekranı sıfırdan çiz
// ============================================================
void drawInterface() {
  tft.fillScreen(COLOR_BG);
  drawHomeStatic();
  updateUIFrame();

  // Durumları kaydet — sadece değiştiğinde güncelleme için
  lastWifiStatus   = (WiFi.status() == WL_CONNECTED);
  lastServerStatus = serverAvailable;
  lastTimeStatus   = timeReady;
  tm ti{};
  if (timeReady && getLocalTime(&ti, 0)) {
    lastMinute = ti.tm_min;
  }
}

// ============================================================
//  drawHomeStatic()  —  Başlık paneli (değişmeyen kısım)
// ============================================================
void drawHomeStatic() {
  tft.fillRect(0, 0, 480, 60, COLOR_PANEL);
  tft.fillRect(0, 0, 480, 4, COLOR_ACCENT);       // Üst vurgu çizgisi

  tft.setTextColor(COLOR_TEXT, COLOR_PANEL);
  tft.setTextSize(3);
  int headerW = tft.textWidth("PERSONEL TAKIP");
  tft.drawString("PERSONEL TAKIP", (480 - headerW) / 2, 12);

  tft.setTextSize(2);
  tft.setTextColor(COLOR_ACCENT, COLOR_PANEL);
  int subW = tft.textWidth("SISTEMI");
  tft.drawString("SISTEMI", (480 - subW) / 2, 35);

  tft.drawLine(0, 59, 480, 59, COLOR_MUTED);       // Alt çizgi
}

// ============================================================
//  updateUIFrame()  —  Saat + durum chipleri + prompt
// ============================================================
void updateUIFrame() {
  drawClockArea();
  drawStatusChips();
  drawPromptArea();
}

// ============================================================
//  checkAndUpdateDisplay()  —  loop'tan çağrılır; değiştiğinde günceller
// ============================================================
void checkAndUpdateDisplay() {
  bool currentWifi   = (WiFi.status() == WL_CONNECTED);
  bool currentServer = serverAvailable;
  bool currentTime   = timeReady;

  tm ti{};
  int currentMinute = -1;
  if (timeReady && getLocalTime(&ti, 0)) currentMinute = ti.tm_min;

  bool statusChanged = (currentWifi   != lastWifiStatus   ||
                        currentServer != lastServerStatus ||
                        currentTime   != lastTimeStatus);
  bool timeChanged   = (currentMinute != lastMinute && currentMinute >= 0);

  if (statusChanged) {
    drawStatusChips();
    lastWifiStatus   = currentWifi;
    lastServerStatus = currentServer;
    lastTimeStatus   = currentTime;
  }
  if (timeChanged) {
    drawClockArea();
    lastMinute = currentMinute;
  }
}

// ============================================================
//  drawClockArea()  —  Saat ve tarih paneli
// ============================================================
void drawClockArea() {
  tft.fillRect(0, 70, 480, 170, COLOR_BG);
  tft.fillRoundRect(40, 85, 400, 100, 12, COLOR_PANEL);
  tft.drawRoundRect(40, 85, 400, 100, 12, COLOR_ACCENT);

  tm ti{};
  if (timeReady && getLocalTime(&ti, 0)) {
    // Saat
    char hmBuf[6]; snprintf(hmBuf, sizeof(hmBuf), "%02d:%02d", ti.tm_hour, ti.tm_min);
    tft.setTextSize(6);
    tft.setTextColor(COLOR_TEXT);
    int w = tft.textWidth(hmBuf);
    tft.drawString(hmBuf, (480 - w) / 2, 110);

    // Tarih
    char dtBuf[11]; snprintf(dtBuf, sizeof(dtBuf), "%02d.%02d.%04d", ti.tm_mday, ti.tm_mon + 1, ti.tm_year + 1900);
    tft.setTextSize(2);
    tft.setTextColor(COLOR_ACCENT);
    int w2 = tft.textWidth(dtBuf);
    tft.drawString(dtBuf, (480 - w2) / 2, 155);
  } else {
    tft.setTextSize(6);
    tft.setTextColor(COLOR_BAD);
    int w = tft.textWidth("--:--");
    tft.drawString("--:--", (480 - w) / 2, 110);

    tft.setTextSize(2);
    tft.setTextColor(COLOR_BAD);
    int w2 = tft.textWidth("SAAT YOK");
    tft.drawString("SAAT YOK", (480 - w2) / 2, 155);
  }
}

// ============================================================
//  drawStatusChips()  —  WiFi / SD / Saat durum göstergesi
// ============================================================
void drawStatusChips() {
  const int chipW = 140, chipH = 25;
  const int totalW = chipW * 3 + 20;
  const int startX = (480 - totalW) / 2;
  const int y = 285;

  bool wifi = (WiFi.status() == WL_CONNECTED);
  drawStatusChip(startX,               y, chipW, chipH, "Wi-Fi",   wifi            ? "OK" : "YOK", wifi            ? COLOR_GOOD : COLOR_BAD);
  drawStatusChip(startX + chipW + 10,  y, chipW, chipH, "Sunucu",  serverAvailable ? "OK" : "YOK", serverAvailable ? COLOR_GOOD : COLOR_BAD);
  drawStatusChip(startX+(chipW+10)*2,  y, chipW, chipH, "Saat",    timeReady       ? "OK" : "YOK", timeReady       ? COLOR_GOOD : COLOR_BAD);
}

// ============================================================
//  drawPromptArea()  —  "KARTINIZI OKUTUN" promptı
//  drawInterface() her kart okumadan sonra fillScreen() ile ekranı
//  sildiği için bu fonksiyon her seferinde yeniden çizmelidir.
// ============================================================
void drawPromptArea() {
  const int cx = 240, cy = 250;
  tft.fillRect(0, 200, 480, 80, COLOR_BG);

  tft.drawCircle(cx, cy, 14, COLOR_ACCENT);
  tft.drawCircle(cx, cy, 20, COLOR_ACCENT);
  tft.drawCircle(cx, cy, 26, COLOR_MUTED);

  tft.setTextSize(2);
  tft.setTextColor(COLOR_TEXT);
  String msg = "KARTINIZI OKUTUN";
  int w = tft.textWidth(msg);
  tft.drawString(msg, cx - w / 2, cy - 8);

  int lineW = w + 20;
  tft.drawLine(cx - lineW / 2, cy + 20, cx + lineW / 2, cy + 20, COLOR_ACCENT);
}

// ============================================================
//  drawStatusChip()  —  Tek bir durum gösterge kutusu
// ============================================================
void drawStatusChip(int x, int y, int w, int h, const String &label, const String &status, uint16_t statusColor) {
  tft.fillRoundRect(x, y, w, h, 8, COLOR_PANEL);
  tft.drawRoundRect(x, y, w, h, 8, statusColor);

  tft.setTextSize(1);
  tft.setTextColor(COLOR_MUTED);
  int labelW = tft.textWidth(label);
  tft.drawString(label, x + (w - labelW) / 2, y + 3);

  tft.setTextColor(statusColor);
  int statusW = tft.textWidth(status);
  tft.drawString(status, x + (w - statusW) / 2, y + 15);
}

// ============================================================
//  drawChip()  —  Sade chip (geriye uyumluluk)
// ============================================================
void drawChip(int x, int y, int w, int h, const String &label, uint16_t fg, uint16_t bg) {
  tft.fillRoundRect(x, y, w, h, 6, bg);
  tft.drawRoundRect(x, y, w, h, 6, TFT_BLACK);
  tft.setTextSize(1);
  tft.setTextColor(fg);
  int tw = tft.textWidth(label);
  tft.drawString(label, x + (w - tw) / 2, y + (h - 8) / 2);
}

// ============================================================
//  drawMessage()  —  Ortada büyük iki satırlı mesaj paneli
// ============================================================
void drawMessage(const String &line1, const String &line2, uint16_t color) {
  const int panelW = 380, panelH = 120;
  const int x = (480 - panelW) / 2, y = 100;

  tft.fillRoundRect(x, y, panelW, panelH, 15, COLOR_PANEL);
  tft.drawRoundRect(x,   y,   panelW,   panelH,   15, color);
  tft.drawRoundRect(x+1, y+1, panelW-2, panelH-2, 14, color);

  tft.setTextSize(3);
  tft.setTextColor(color);
  int w1 = tft.textWidth(line1);
  tft.drawString(line1, (480 - w1) / 2, y + 25);

  if (line2.length() > 0) {
    tft.setTextSize(2);
    tft.setTextColor(COLOR_TEXT);
    int w2 = tft.textWidth(line2);
    tft.drawString(line2, (480 - w2) / 2, y + 70);
  }
}

// ============================================================
//  showStatus()  —  Alt bilgi şeridi
// ============================================================
void showStatus(const String &msg, uint16_t color) {
  tft.fillRect(0, 315, 480, 5, COLOR_BG);
  tft.setTextColor(color, COLOR_BG);
  tft.setTextSize(1);
  int w = tft.textWidth(msg);
  tft.drawString(msg, (480 - w) / 2, 315);
}

// ============================================================
//  showIP3s()  —  3 saniye IP göster
// ============================================================
void showIP3s() {
  String ip = WiFi.isConnected() ? WiFi.localIP().toString() : String("Wi-Fi yok");
  drawMessage("Cihaz IP", ip, COLOR_ACCENT);
  delay(3000);
}

// ============================================================
//  birthdayCelebrate()  —  Doğum günü animasyonu
// ============================================================
void birthdayCelebrate(const String &asciiName) {
  for (int i = 5; i >= 1; --i) {
    drawMessage("Dogum gunun", asciiName, TFT_MAGENTA);
    tft.setTextSize(3);
    tft.setTextColor(COLOR_GOOD);
    int w = tft.textWidth(String(i));
    tft.drawString(String(i), (480 - w) / 2, 120);
    playTone(1200, 120);
    delay(200);
  }
  for (int r = 10; r <= 60; r += 10) {
    tft.drawCircle(380, 110, r, COLOR_WARN);
    playTone(1500, 60);
    delay(60);
  }
  drawMessage("Kutlu olsun!", asciiName, COLOR_GOOD);
  delay(1800);
}
