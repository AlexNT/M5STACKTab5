// Екран інвертора Deye. Опис у include/deye_screen.h.
//
// Розмітка 1280x720 (під верхнім рядком 64 px):
//   картка «схема» x 10..870, y 72..712: шість вузлів як на порталі Deye, пунктирні лінії до
//     інвертора в центрі, стрілка на лінії показує напрямок потоку, кольорова лінія = потік є;
//   праворуч x 880..1270 чотири картки: АКБ, мережа, інвертор, навантаження.
// Вузол «Дім» з порталу Deye замінено на «Генератор»: у карті регістрів шлюзу немає
// потужності домашнього навантаження з боку мережі, зате є порт Gen (181/166/196).

#include "deye_screen.h"

#include "deye_modbus.h"
#include "gfx.h"
#include "lang_ua.h"

static constexpr uint16_t LINE_IDLE = rgb(80, 88, 105);
static constexpr uint16_t FLOW_PV   = rgb(255, 200, 40);
static constexpr uint16_t FLOW_GRID = rgb(60, 170, 250);
static constexpr uint16_t FLOW_BATT = rgb(70, 200, 110);
static constexpr uint16_t FLOW_LOAD = rgb(255, 145, 60);
static constexpr uint16_t ICON_COL  = rgb(225, 232, 245);
static constexpr int BOX = 76;     // розмір рамки значка вузла
static constexpr int FLOW_MIN_W = 5;  // менше за 5 Вт вважається відсутністю потоку (шум вимірювання)

struct Pt { int16_t x, y; };

// Вузли: центр рамки значка
static constexpr Pt N_PV = {120, 170}, N_GRID = {760, 170}, N_INV = {440, 392};
static constexpr Pt N_BATT = {120, 610}, N_UPS = {440, 610}, N_GEN = {760, 610};

// Лінії від вузла до інвертора (останню точку стрілка вказує, якщо потік іде в інвертор)
static const Pt L_PV[]   = {{158, 170}, {320, 170}, {320, 378}, {402, 378}};
static const Pt L_GRID[] = {{722, 170}, {560, 170}, {560, 378}, {478, 378}};
static const Pt L_BATT[] = {{158, 610}, {320, 610}, {320, 406}, {402, 406}};
static const Pt L_UPS[]  = {{440, 572}, {440, 430}};
static const Pt L_GEN[]  = {{722, 610}, {560, 610}, {560, 406}, {478, 406}};

// "850 Вт" або "3.20 кВт"; withSign: показувати «+» для додатних (АКБ, мережа)
static String FmtW(float w, bool withSign = false) {
  String s = (withSign && w > 0) ? "+" : "";
  if (fabsf(w) < 1000) s += String((int)lroundf(w)) + " " + TXT_UNIT_W;
  else s += String(w / 1000.0f, 2) + " " + TXT_UNIT_KW;
  return s;
}

// Пунктир 10 px штрих / 7 px проміжок, товщина 2 px
static void DashedSeg(Pt a, Pt b, uint16_t c) {
  float dx = b.x - a.x, dy = b.y - a.y, len = sqrtf(dx * dx + dy * dy);
  if (len < 1) return;
  float ux = dx / len, uy = dy / len;
  for (float t = 0; t < len; t += 17) {
    float t2 = fminf(t + 10, len);
    Gfx.drawWideLine(a.x + ux * t, a.y + uy * t, a.x + ux * t2, a.y + uy * t2, 1.2f, c);
  }
}

// Трикутна стрілка з вістрям у точці tip, напрямок з from у tip
static void Arrow(Pt from, Pt tip, uint16_t c) {
  float dx = tip.x - from.x, dy = tip.y - from.y, len = sqrtf(dx * dx + dy * dy);
  if (len < 1) return;
  float ux = dx / len, uy = dy / len;
  float bx = tip.x - ux * 14, by = tip.y - uy * 14;
  Gfx.fillTriangle(tip.x, tip.y, bx - uy * 7, by + ux * 7, bx + uy * 7, by - ux * 7, c);
}

// Лінія вузла. dir: +1 потік від вузла до інвертора, -1 від інвертора до вузла, 0 немає
static void FlowLine(const Pt *p, int n, int dir, uint16_t color) {
  uint16_t c = dir ? color : LINE_IDLE;
  for (int i = 0; i + 1 < n; i++) DashedSeg(p[i], p[i + 1], c);
  if (dir > 0) Arrow(p[n - 2], p[n - 1], c);
  else if (dir < 0) Arrow(p[1], p[0], c);
}

static void NodeBox(Pt n, bool highlight) {
  Gfx.fillRoundRect(n.x - BOX / 2, n.y - BOX / 2, BOX, BOX, 12, Col::Button);
  Gfx.drawRoundRect(n.x - BOX / 2, n.y - BOX / 2, BOX, BOX, 12, highlight ? Col::Accent : Col::PanelEdge);
}

// ---- Значки вузлів (прості векторні, в межах рамки 76 px) ----
static void IconPV(Pt n) {
  // Панель: паралелограм 3 x 2 комірки і сонце над нею
  Gfx.fillCircle(n.x + 18, n.y - 20, 7, FLOW_PV);
  int x0 = n.x - 24, y0 = n.y - 8, w = 44, h = 30;
  Gfx.drawRect(x0, y0, w, h, ICON_COL);
  for (int i = 1; i < 3; i++) Gfx.drawFastVLine(x0 + w * i / 3, y0, h, ICON_COL);
  Gfx.drawFastHLine(x0, y0 + h / 2, w, ICON_COL);
  Gfx.drawFastVLine(n.x - 2, y0 + h, 8, ICON_COL);
}
static void IconGrid(Pt n) {
  // Опора ЛЕП: дві похилі ноги, траверси
  Gfx.drawLine(n.x, n.y - 28, n.x - 18, n.y + 26, ICON_COL);
  Gfx.drawLine(n.x, n.y - 28, n.x + 18, n.y + 26, ICON_COL);
  Gfx.drawFastHLine(n.x - 22, n.y - 14, 44, ICON_COL);
  Gfx.drawFastHLine(n.x - 16, n.y, 32, ICON_COL);
  Gfx.drawLine(n.x - 12, n.y, n.x + 15, n.y + 22, ICON_COL);
  Gfx.drawLine(n.x + 12, n.y, n.x - 15, n.y + 22, ICON_COL);
}
static void IconInverter(Pt n) {
  Gfx.drawRoundRect(n.x - 20, n.y - 26, 40, 52, 6, ICON_COL);
  Gfx.drawRoundRect(n.x - 12, n.y - 18, 24, 16, 3, ICON_COL);
  Gfx.drawCircle(n.x, n.y + 12, 6, ICON_COL);
}
static void IconBattery(Pt n, float soc) {
  int x0 = n.x - 26, y0 = n.y - 10, w = 46, h = 26;
  uint16_t c = soc > 40 ? FLOW_BATT : soc > 15 ? Col::Partial : Col::Alert;
  Gfx.drawRoundRect(x0, y0, w, h, 4, ICON_COL);
  Gfx.fillRect(x0 + w, y0 + 8, 5, 10, ICON_COL);
  Gfx.fillRect(x0 + 3, y0 + 3, (int)((w - 6) * constrain(soc, 0.0f, 100.0f) / 100), h - 6, c);
  SetFont(F18);
  DrawText(n.x, n.y - 34, String((int)soc) + "%", CENTER, Col::Accent);
}
static void IconUps(Pt n) {
  Gfx.drawRoundRect(n.x - 24, n.y - 22, 48, 34, 4, ICON_COL);
  Gfx.drawFastVLine(n.x, n.y + 12, 8, ICON_COL);
  Gfx.drawFastHLine(n.x - 14, n.y + 20, 28, ICON_COL);
  SetFont(F18);
  DrawText(n.x, n.y - 16, "UPS", CENTER, ICON_COL);
}
static void IconGen(Pt n) {
  Gfx.drawCircle(n.x, n.y, 22, ICON_COL);
  SetFont(F24);
  DrawText(n.x, n.y - 13, "G", CENTER, ICON_COL);
}

// Підпис під вузлом: значення і назва
static void NodeLabel(Pt n, const String &value, const String &name, uint16_t nameCol = Col::TextDim) {
  SetFont(F24);
  DrawText(n.x, n.y + BOX / 2 + 6, value, CENTER, Col::Text);
  SetFont(F18);
  DrawText(n.x, n.y + BOX / 2 + 36, name, CENTER, nameCol);
}

static int Dir(float powerW, bool positiveIsIn) {
  if (fabsf(powerW) < FLOW_MIN_W) return 0;
  return ((powerW > 0) == positiveIsIn) ? 1 : -1;
}

static const String &RunStateText(uint16_t s) {
  static const String *names[] = {&TXT_DEYE_STANDBY, &TXT_DEYE_SELFCHECK, &TXT_DEYE_NORMAL, &TXT_DEYE_ALARM, &TXT_DEYE_FAULT};
  return s < 5 ? *names[s] : TXT_DEYE_UNKNOWN;
}

static void DrawFlow(const DeyeData &d, bool online) {
  DrawPanel(10, 72, 860, 640);
  SetFont(F24);
  DrawText(30, 84, TXT_DEYE_FLOW, LEFT, Col::Text);

  // Напрямки: PV лише в інвертор; мережа «+» купівля = в інвертор; АКБ «+» розряд = в інвертор;
  // навантаження й генератор: навантаження лише з інвертора, генератор лише в інвертор
  int dPV = online ? Dir(d.pvTotalW, true) : 0;
  int dGrid = online ? Dir(d.gridPowerW, true) : 0;
  int dBatt = online ? Dir(d.battPowerW, true) : 0;
  int dUps = online ? Dir(d.loadPowerW, false) : 0;
  int dGen = online ? Dir(d.genPowerW, true) : 0;
  FlowLine(L_PV, 4, dPV, FLOW_PV);
  FlowLine(L_GRID, 4, dGrid, FLOW_GRID);
  FlowLine(L_BATT, 4, dBatt, FLOW_BATT);
  FlowLine(L_UPS, 2, dUps, FLOW_LOAD);
  FlowLine(L_GEN, 4, dGen, FLOW_LOAD);

  NodeBox(N_PV, dPV);
  IconPV(N_PV);
  NodeBox(N_GRID, dGrid);
  IconGrid(N_GRID);
  NodeBox(N_INV, true);
  IconInverter(N_INV);
  NodeBox(N_BATT, dBatt);
  IconBattery(N_BATT, online ? d.battSoc : 0);
  NodeBox(N_UPS, dUps);
  IconUps(N_UPS);
  NodeBox(N_GEN, dGen);
  IconGen(N_GEN);

  String na = "--";
  NodeLabel(N_PV, online ? FmtW(d.pvTotalW) : na, TXT_DEYE_PV);
  NodeLabel(N_BATT, online ? FmtW(d.battPowerW, true) : na, TXT_DEYE_BATT);
  NodeLabel(N_UPS, online ? FmtW(d.loadPowerW) : na, TXT_DEYE_LOAD);
  NodeLabel(N_GEN, online ? FmtW(d.genPowerW) : na, TXT_DEYE_GEN);
  // Мережа: замість назви стан реле, зеленим «є» або червоним «немає», як «On grid» на порталі
  if (online) NodeLabel(N_GRID, FmtW(d.gridPowerW, true), d.gridRelayOn ? TXT_DEYE_ON_GRID : TXT_DEYE_OFF_GRID,
                        d.gridRelayOn ? Col::Good : Col::Alert);
  else NodeLabel(N_GRID, na, TXT_DEYE_GRID);
  // Інвертор: підпис праворуч від рамки, щоб не перетинати лінію до навантаження
  SetFont(F24);
  DrawText(N_INV.x + BOX / 2 + 12, N_INV.y - 30, TXT_DEYE_INVERTER, LEFT, Col::Text);
  SetFont(F18);
  if (online) {
    uint16_t sc = d.runState == 2 ? Col::Good : d.runState >= 3 ? Col::Alert : Col::Partial;
    DrawText(N_INV.x + BOX / 2 + 12, N_INV.y, RunStateText(d.runState), LEFT, sc);
    DrawText(N_INV.x + BOX / 2 + 12, N_INV.y + 22, FmtW(d.inverterPowerW), LEFT, Col::TextDim);
  }

  if (!online) {
    SetFont(F24);
    String e = DeyeLastError().length() ? DeyeLastError() : TXT_DEYE_WAITING;
    DrawText(440, 486, e, CENTER, Col::Partial);
  }
}

// Картка деталей: заголовок і рядки «назва ... значення»
static void Card(int y, int h, const String &title) {
  DrawPanel(880, y, 390, h);
  SetFont(F24);
  DrawText(896, y + 10, title, LEFT, Col::Text);
}
static void Row(int y, const String &name, const String &value, uint16_t vc = Col::Text) {
  SetFont(F18);
  DrawText(896, y, name, LEFT, Col::TextDim);
  DrawText(1256, y, value, RIGHT, vc);
}

static void DrawCards(const DeyeData &d, bool online) {
  String na = "--";
  // АКБ
  Card(72, 170, TXT_DEYE_BATT);
  SetFont(F48);
  uint16_t sc = d.battSoc > 40 ? FLOW_BATT : d.battSoc > 15 ? Col::Partial : Col::Alert;
  DrawText(896, 112, online ? String((int)d.battSoc) + "%" : na, LEFT, online ? sc : Col::TextDim);
  SetFont(F18);
  int y = 112;
  // Праворуч від великого відсотка лише значення з одиницями: для назв («Температура» 18 px = 125 px)
  // поруч з відсотком 48 px (до 150 px) місця в картці 390 px не лишається
  auto r2 = [&](const String &, const String &v) {
    DrawText(1256, y, v, RIGHT, Col::Text);
    y += 24;
  };
  r2(TXT_DEYE_VOLT, online ? String(d.battVoltage, 2) + " " + TXT_UNIT_V : na);
  r2(TXT_DEYE_CURR, online ? String(d.battCurrentA, 2) + " " + TXT_UNIT_A : na);
  r2(TXT_DEYE_POWER, online ? FmtW(d.battPowerW, true) : na);
  r2(TXT_DEYE_TEMP, online ? String(d.battTempC, 1) + "°C" : na);
  SetFont(F18);
  DrawText(896, 212, online ? (d.battPowerW < -FLOW_MIN_W ? TXT_DEYE_CHARGING : d.battPowerW > FLOW_MIN_W ? TXT_DEYE_DISCHARGING : TXT_DEYE_IDLE) : "",
           LEFT, Col::TextDim);

  // Мережа
  Card(250, 150, TXT_DEYE_GRID);
  Row(290, "L1", online ? String(d.gridVoltA, 1) + " " + TXT_UNIT_V + "  " + String(d.gridCurrentA, 2) + " " + TXT_UNIT_A : na);
  // L2 показується лише якщо фаз 2 і більше (як у шлюзі; кількість фаз з регістра 18 не підтверджена)
  if (!online || d.phaseCount >= 2) Row(314, "L2", online ? String(d.gridVoltB, 1) + " " + TXT_UNIT_V : na);
  Row(338, TXT_DEYE_FREQ, online ? String(d.freqHz, 2) + " " + TXT_UNIT_HZ : na);
  Row(362, TXT_DEYE_POWER, online ? FmtW(d.gridPowerW, true) : na);

  // Інвертор
  Card(408, 150, TXT_DEYE_INVERTER);
  Row(448, TXT_DEYE_STATE, online ? RunStateText(d.runState) : na, online && d.runState == 2 ? Col::Good : Col::Partial);
  Row(472, TXT_DEYE_POWER, online ? FmtW(d.inverterPowerW) : na);
  Row(496, TXT_DEYE_PV_TODAY, online ? String(d.pvDailyKWh, 1) + " " + TXT_UNIT_KWH : na);
  String pv;
  int n = (d.mpptCount >= 1 && d.mpptCount <= 4) ? d.mpptCount : 4;
  for (int i = 0; online && i < n; i++) pv += (i ? " / " : "") + String((int)d.pvPowerW[i]);
  Row(520, "PV1-" + String(n) + ", " + TXT_UNIT_W, online ? pv : na);

  // Навантаження
  Card(566, 146, TXT_DEYE_LOAD);
  Row(606, "L1", online ? FmtW(d.loadPowerA) + "  " + String(d.loadVoltA, 1) + " " + TXT_UNIT_V : na);
  if (!online || d.phaseCount >= 2) Row(630, "L2", online ? FmtW(d.loadPowerB) + "  " + String(d.loadVoltB, 1) + " " + TXT_UNIT_V : na);
  Row(654, TXT_DEYE_TOTAL, online ? FmtW(d.loadPowerW) : na);
  if (online) {
    uint32_t age = (millis() - d.okMs) / 1000;
    Row(680, TXT_UPDATED, String(age) + " " + TXT_SEC_AGO, Col::TextDim);
  }
}

void DrawDeyeScreen() {
  Gfx.fillScreen(Col::Bg);
  DrawStatusBar(TXT_DEYE_TITLE, SCR_DEYE);
  const DeyeData &d = Deye();
  bool online = DeyeOnline();
  DrawFlow(d, online);
  DrawCards(d, online);
}
