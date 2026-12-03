// Екран підключення до WiFi. Опис у include/wifi_screen.h.
//
// Два стани: список знайдених мереж і введення пароля. Пошук (WiFi.scanNetworks) і
// підключення блокують виконання на кілька секунд, тому перед ними на екран виводиться
// повідомлення «Пошук...» / «Підключення...» (малюється і одразу показується GfxPush).

#include "wifi_screen.h"

#include <WiFi.h>

#include "gfx.h"
#include "keyboard.h"
#include "lang_ua.h"
#include "net_wifi.h"
#include "settings_store.h"

struct NetEntry {
  String ssid;
  int rssi;
  bool open;
};

static constexpr int MAX_NETS = 30;
static constexpr int ROWS_PER_PAGE = 8;
static constexpr int ROW_Y0 = 140;
static constexpr int ROW_H = 64;

static NetEntry nets[MAX_NETS];
static int netCount = 0;
static int page = 0;
static bool passwordMode = false;
static String selSsid, passText, message;
static bool showPass = false;

static const UiButton BTN_RESCAN  = {1060, 76, 200, 52};
static const UiButton BTN_PREV    = {20, 662, 120, 50};
static const UiButton BTN_NEXT    = {150, 662, 120, 50};
static const UiButton BTN_SHOW    = {960, 140, 220, 70};
static const UiButton BTN_CANCEL  = {1000, 224, 180, 56};

static void ShowNow() {
  DrawWifiScreen();
  GfxPush();
}

static void Scan() {
  message = TXT_WIFI_SCANNING;
  ShowNow();
  int n = WiFi.scanNetworks();
  netCount = 0;
  for (int i = 0; i < n && netCount < MAX_NETS; i++) {
    String s = WiFi.SSID(i);
    if (s.length() == 0) continue;  // приховані мережі без імені пропускаються
    bool dup = false;
    for (int j = 0; j < netCount; j++) {
      if (nets[j].ssid == s) {      // одна мережа з кількох точок доступу: лишити найсильнішу
        if (WiFi.RSSI(i) > nets[j].rssi) nets[j].rssi = WiFi.RSSI(i);
        dup = true;
        break;
      }
    }
    if (!dup) nets[netCount++] = {s, WiFi.RSSI(i), WiFi.encryptionType(i) == WIFI_AUTH_OPEN};
  }
  WiFi.scanDelete();
  // За силою сигналу, найсильніші зверху (вставками, мереж мало)
  for (int i = 1; i < netCount; i++) {
    NetEntry key = nets[i];
    int j = i - 1;
    while (j >= 0 && nets[j].rssi < key.rssi) { nets[j + 1] = nets[j]; j--; }
    nets[j + 1] = key;
  }
  page = 0;
  message = n < 0 ? TXT_WIFI_SCAN_FAILED : (netCount ? "" : TXT_WIFI_NONE_FOUND);
  Serial.printf("WiFi: знайдено мереж %d\n", netCount);
}

void WifiScreenEnter() {
  passwordMode = false;
  message = "";
  Scan();
}

// Замок для захищених мереж: дужка і корпус
static void DrawLock(int x, int y, uint16_t c) {
  Gfx.drawArc(x + 10, y + 10, 9, 6, 180, 360, c);
  Gfx.fillRect(x + 1, y + 10, 4, 4, c);
  Gfx.fillRect(x + 15, y + 10, 4, 4, c);
  Gfx.fillRoundRect(x - 1, y + 13, 22, 16, 3, c);
}

static void DrawSignal(int x, int y, int rssi) {
  int bars = rssi > -55 ? 4 : rssi > -67 ? 3 : rssi > -78 ? 2 : 1;
  for (int i = 0; i < 4; i++) {
    int h = 8 + i * 7;
    Gfx.fillRect(x + i * 9, y + 30 - h, 6, h, i < bars ? Col::Good : Col::NoData);
  }
}

static void DrawList() {
  SetFont(F32);
  DrawText(20, 84, TXT_WIFI_NETWORKS, LEFT, Col::Text);
  SetFont(F24);
  String st = WifiConnected() ? TXT_WIFI_CONNECTED + " " + WiFi.SSID() + ", " + WiFi.localIP().toString()
                              : TXT_WIFI_NOT_CONNECTED;
  DrawText(1040, 92, st, RIGHT, WifiConnected() ? Col::Good : Col::Partial);
  DrawButton(BTN_RESCAN, TXT_WIFI_RESCAN);

  for (int r = 0; r < ROWS_PER_PAGE; r++) {
    int i = page * ROWS_PER_PAGE + r;
    if (i >= netCount) break;
    int y = ROW_Y0 + r * ROW_H;
    bool current = WifiConnected() && nets[i].ssid == WiFi.SSID();
    Gfx.fillRoundRect(20, y, 1240, ROW_H - 6, 10, current ? Col::ButtonOn : Col::Panel);
    Gfx.drawRoundRect(20, y, 1240, ROW_H - 6, 10, Col::PanelEdge);
    DrawSignal(40, y + 13, nets[i].rssi);
    SetFont(F32);
    DrawText(100, y + 11, nets[i].ssid, LEFT, Col::Text);
    SetFont(F18);
    DrawText(1180, y + 19, String(nets[i].rssi) + " дБм", RIGHT, Col::TextDim);
    if (!nets[i].open) DrawLock(1210, y + 12, Col::TextDim);
  }

  int pages = (netCount + ROWS_PER_PAGE - 1) / ROWS_PER_PAGE;
  if (pages > 1) {
    DrawButton(BTN_PREV, "<", false, F32);
    DrawButton(BTN_NEXT, ">", false, F32);
    SetFont(F24);
    DrawText(290, 674, String(page + 1) + " / " + String(pages), LEFT, Col::TextDim);
  }
  SetFont(F24);
  DrawText(SCREEN_W / 2 + 100, 674, message, CENTER, Col::Partial);
}

static void DrawPassword() {
  SetFont(F32);
  DrawText(20, 84, TXT_WIFI_NETWORK + " " + selSsid, LEFT, Col::Text);
  Gfx.fillRoundRect(100, 140, 840, 70, 10, Col::Panel);
  Gfx.drawRoundRect(100, 140, 840, 70, 10, Col::Accent);
  String shown = passText;
  if (!showPass) {
    shown = "";
    for (size_t i = 0; i < passText.length(); i++) shown += '*';
  }
  SetFont(F32);
  if (passText.length() == 0) DrawText(120, 158, TXT_WIFI_PASSWORD, LEFT, Col::TextDim);
  else {
    // Довгий пароль: показати хвіст, що вміщається в поле
    while (TextWidth(shown) > 800 && shown.length() > 1) shown.remove(0, 1);
    int w = DrawText(120, 158, shown, LEFT, Col::Text);
    Gfx.fillRect(122 + w, 152, 3, 46, Col::Accent);  // курсор
  }
  DrawButton(BTN_SHOW, showPass ? TXT_WIFI_HIDE : TXT_WIFI_SHOW);
  DrawButton(BTN_CANCEL, TXT_CANCEL);
  SetFont(F24);
  DrawText(100, 238, message, LEFT, Col::Partial);
  DrawKeyboard(TXT_WIFI_CONNECT);
}

void DrawWifiScreen() {
  Gfx.fillScreen(Col::Bg);
  DrawStatusBar(TXT_WIFI_TITLE, SCR_WIFI);
  if (passwordMode) DrawPassword();
  else DrawList();
}

// Підключення до вибраної мережі. true при успіху (мережа збережена в NVS).
static bool ConnectSelected() {
  message = TXT_WIFI_CONNECTING + " " + selSsid + "...";
  ShowNow();
  if (WifiConnect(selSsid, passText, 15000)) {
    SettingsSaveWifi(selSsid, passText);
    message = "";
    return true;
  }
  message = TXT_WIFI_FAILED;
  return false;
}

ScreenId WifiScreenTap(int x, int y) {
  if (passwordMode) {
    if (BTN_SHOW.Hit(x, y)) { showPass = !showPass; return SCR_NONE; }
    if (BTN_CANCEL.Hit(x, y)) { passwordMode = false; message = ""; return SCR_NONE; }
    int16_t k = KeyboardTap(x, y);
    if (k == KB_BKSP) {
      if (passText.length()) passText.remove(passText.length() - 1);
    } else if (k == KB_ENTER) {
      if (ConnectSelected()) return SCR_WEATHER;
    } else if (k > 0 && passText.length() < 63) {  // WPA2: пароль до 63 символів
      passText += (char)k;
    }
    return SCR_NONE;
  }

  if (BTN_RESCAN.Hit(x, y)) { Scan(); return SCR_NONE; }
  int pages = (netCount + ROWS_PER_PAGE - 1) / ROWS_PER_PAGE;
  if (pages > 1 && BTN_PREV.Hit(x, y)) { page = (page + pages - 1) % pages; return SCR_NONE; }
  if (pages > 1 && BTN_NEXT.Hit(x, y)) { page = (page + 1) % pages; return SCR_NONE; }
  if (y >= ROW_Y0 && y < ROW_Y0 + ROWS_PER_PAGE * ROW_H) {
    int i = page * ROWS_PER_PAGE + (y - ROW_Y0) / ROW_H;
    if (i < netCount) {
      selSsid = nets[i].ssid;
      // Для збереженої мережі пароль підставляється, щоб не вводити його знову
      passText = (selSsid == Settings.wifiSsid) ? Settings.wifiPass : "";
      showPass = false;
      message = "";
      if (nets[i].open) return ConnectSelected() ? SCR_WEATHER : SCR_NONE;
      passwordMode = true;
      KeyboardReset();
    }
  }
  return SCR_NONE;
}
