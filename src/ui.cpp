#include "ui.h"

#include <lvgl.h>
#include <string.h>

#include <initializer_list>

#include "config.h"

LV_FONT_DECLARE(inter_10)
LV_FONT_DECLARE(inter_11)
LV_FONT_DECLARE(inter_12)
LV_FONT_DECLARE(inter_12_semi)
LV_FONT_DECLARE(inter_14_semi)
LV_FONT_DECLARE(inter_18_semi)
LV_FONT_DECLARE(inter_28_semi)

namespace ui {

namespace {
using tiles::Rgb;
namespace col = tiles::color;

// Горизонтально 320×240 (макет «Горизонтально A», 29.11.2026): рамка 6 px, зазор 5, рядки згори й знизу по 26 px,
// плитки 2×2 по 151×96 (зі смужкою проміжку внизу — 151×80)
constexpr int SW = 320, SH = 240;
constexpr int M = 6, GAP = 5, TOP_H = 26;
constexpr int TOP_BASE = 18;                                    // базова лінія тексту в рядку згори / смужці
constexpr int TILE_W = (SW - 2 * M - GAP) / 2;                  // 151
constexpr int TILE_Y0 = M + TOP_H + GAP;                        // 37
constexpr int TILE_H = (SH - M - TILE_Y0 - GAP) / 2;            // 96
constexpr int TP = 10;                                          // відступ усередині плитки
constexpr Rgb SETUP_FRAME = 0x1E6FB5;

lv_color_t c(Rgb rgb) { return lv_color_hex(rgb); }

int textWidth(const char* t, const lv_font_t* f) {
  lv_point_t p;
  lv_text_get_size(&p, t, f, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
  return p.x;
}

lv_obj_t* box(lv_obj_t* parent, int x, int y, int w, int h, Rgb bg, int radius) {
  lv_obj_t* o = lv_obj_create(parent);
  lv_obj_remove_style_all(o);
  lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, w, h);
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(o, c(bg), 0);
  lv_obj_set_style_radius(o, radius, 0);
  return o;
}

lv_obj_t* label(lv_obj_t* parent, const lv_font_t* f, Rgb color) {
  lv_obj_t* l = lv_label_create(parent);
  lv_obj_set_style_text_font(l, f, 0);
  lv_obj_set_style_text_color(l, c(color), 0);
  lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_CLIP);
  lv_label_set_text(l, "");
  return l;
}

lv_obj_t* wrapLabel(lv_obj_t* parent, const lv_font_t* f, Rgb color, int width) {
  lv_obj_t* l = label(parent, f, color);
  lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_set_width(l, width);
  return l;
}

void baseline(lv_obj_t* l, int y) {
  const lv_font_t* f = lv_obj_get_style_text_font(l, LV_PART_MAIN);
  lv_obj_set_y(l, y - (f->line_height - f->base_line));
}

void setText(lv_obj_t* l, const char* t, Rgb color) {
  if (strcmp(lv_label_get_text(l), t)) lv_label_set_text(l, t);
  lv_obj_set_style_text_color(l, c(color), 0);
}

void show(lv_obj_t* o, bool v) {
  if (v) lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

// ⚡ — ламана 2× (22×28); з рисочкою навскіс — «світла немає»
const lv_point_precise_t BOLT[] = {{16, 0}, {2, 16}, {12, 16}, {10, 26}, {22, 10}, {12, 10}, {16, 0}};
const lv_point_precise_t SLASH[] = {{0, 2}, {22, 28}};
const lv_point_precise_t CHECK[] = {{1, 6}, {4, 9}, {10, 2}};

lv_obj_t* line(lv_obj_t* parent, const lv_point_precise_t* pts, int n, int width, Rgb color) {
  lv_obj_t* l = lv_line_create(parent);
  lv_line_set_points(l, pts, n);
  lv_obj_set_style_line_width(l, width, 0);
  lv_obj_set_style_line_color(l, c(color), 0);
  lv_obj_set_style_line_rounded(l, true, 0);
  return l;
}

// ── Значок Wi-Fi (дві дуги й крапка; без зв'язку — сірий з помаранчевою рискою) ──
struct WifiUi {
  lv_obj_t *box, *outer, *inner, *dot, *slash;
};
const lv_point_precise_t WIFI_SLASH[] = {{1, 1}, {14, 12}};

lv_obj_t* arcPart(lv_obj_t* parent, int size, int x, int y) {
  lv_obj_t* a = lv_arc_create(parent);
  lv_obj_remove_style_all(a);
  lv_obj_set_size(a, size, size);
  lv_obj_set_pos(a, x, y);
  lv_arc_set_bg_angles(a, 0, 0);
  lv_arc_set_angles(a, 225, 315);
  lv_obj_set_style_arc_width(a, 2, LV_PART_INDICATOR);
  lv_obj_set_style_arc_rounded(a, true, LV_PART_INDICATOR);
  lv_obj_remove_flag(a, LV_OBJ_FLAG_CLICKABLE);
  return a;
}

void createWifi(WifiUi& w, lv_obj_t* parent) {
  w.box = box(parent, 0, 0, 16, 13, col::CARD, 0);
  lv_obj_set_style_bg_opa(w.box, LV_OPA_TRANSP, 0);
  w.outer = arcPart(w.box, 18, -1, 1);
  w.inner = arcPart(w.box, 10, 3, 5);
  w.dot = box(w.box, 6, 9, 4, 4, col::TEXT, 2);
  w.slash = line(w.box, WIFI_SLASH, 2, 2, col::WARN);
}

void applyWifi(WifiUi& w, tiles::Wifi s, int right, int top) {
  Rgb color = s == tiles::Wifi::Ok ? col::TEXT : s == tiles::Wifi::Weak ? col::ALERT_YELLOW : col::STALE;
  lv_obj_set_style_arc_color(w.outer, c(s == tiles::Wifi::Weak ? col::STALE : color), LV_PART_INDICATOR);
  lv_obj_set_style_arc_color(w.inner, c(color), LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(w.dot, c(color), 0);
  show(w.slash, s == tiles::Wifi::Off);
  lv_obj_set_pos(w.box, right - 16, top);
}

// ── Основний екран ──
struct TileUi {
  lv_obj_t *box, *title, *boltBg, *bolt, *slash, *big, *unit, *text, *sub, *bar, *barFill;
};

struct MainUi {
  lv_obj_t *scr, *topBox, *top, *clock;
  WifiUi wifi;
  TileUi t[4];
  lv_obj_t *msgBox, *msgTitle, *msgText;
  // смужка поточного проміжку внизу (27.11.2026); з нею плитки нижчі на TOP_H + GAP
  lv_obj_t *bar, *barPast, *barCursor, *barFrom, *barTo, *barMsg;
  bool compact;
} S;

constexpr int TILE_H_COMPACT = (SH - M - TOP_H - GAP - TILE_Y0 - GAP) / 2;  // 80
constexpr int BAR_IN = SW - 2 * M - 4;                                          // ширина смужки всередині обвідки

void createTile(TileUi& u, int x, int y) {
  u.box = box(S.scr, x, y, TILE_W, TILE_H, col::CARD, 10);
  u.title = label(u.box, &inter_14_semi, col::MUTED);
  lv_obj_set_x(u.title, TP);
  baseline(u.title, 21);
  u.boltBg = line(u.box, BOLT, 7, 4, col::TEXT_DARK);
  u.bolt = line(u.box, BOLT, 7, 2, col::BOLT);
  u.slash = line(u.box, SLASH, 2, 2, col::UNIT);
  // блискавка — у правому верхньому куті (у горизонтальній плитці під назвою місця немає)
  for (lv_obj_t* o : {u.boltBg, u.bolt, u.slash}) lv_obj_set_pos(o, TILE_W - 4 - TP - 22, 8);
  u.big = label(u.box, &inter_28_semi, col::TEXT);
  lv_obj_set_x(u.big, TP);
  baseline(u.big, 60);
  u.unit = label(u.box, &inter_14_semi, col::UNIT);
  baseline(u.unit, 60);
  u.text = label(u.box, &inter_18_semi, col::TEXT);
  lv_obj_set_x(u.text, TP);
  baseline(u.text, 56);
  u.bar = box(u.box, TP, 66, TILE_W - 4 - 2 * TP, 8, col::CARD_OFF, 4);
  lv_obj_set_style_clip_corner(u.bar, true, 0);
  u.barFill = box(u.bar, 0, 0, 10, 8, col::SOC_GREEN, 0);
  u.sub = label(u.box, &inter_12, col::MUTED);  // один рядок — плитка низька
  lv_obj_set_width(u.sub, TILE_W - 4 - 2 * TP);
  lv_obj_set_x(u.sub, TP);
  lv_obj_set_y(u.sub, 76);
}

void applyTile(TileUi& u, const tiles::Tile& t) {
  lv_obj_set_style_bg_color(u.box, c(t.bg), 0);
  // Кожна плитка з обвідкою: на чорному тлі межі плиток видно й під кутом
  lv_obj_set_style_border_width(u.box, 2, 0);  // однакова товщина — вміст плиток не зсувається
  lv_obj_set_style_border_color(u.box, c(t.border ? t.border : t.bg == col::CARD_LIGHT ? col::CARD_LIGHT : col::CARD_EDGE), 0);
  setText(u.title, t.title, t.titleColor);
  show(u.boltBg, t.icon == tiles::Icon::BoltOn);
  show(u.bolt, t.icon != tiles::Icon::None);
  show(u.slash, t.icon == tiles::Icon::BoltOff);
  lv_obj_set_style_line_color(u.bolt, c(t.icon == tiles::Icon::BoltOn ? col::BOLT : col::UNIT), 0);

  bool digits = *t.big;
  show(u.big, digits);
  show(u.unit, digits && *t.unit);
  show(u.text, !digits && *t.text);
  if (digits) {
    setText(u.big, t.big, t.valueColor);
    setText(u.unit, t.unit, t.unitColor);
    lv_obj_set_x(u.unit, TP + textWidth(t.big, &inter_28_semi) + 3);
  } else {
    setText(u.text, t.text, t.valueColor);
  }
  show(u.bar, t.bar);
  if (t.bar) {
    float f = t.barFrac < 0 ? 0 : t.barFrac > 1 ? 1 : t.barFrac;
    int w = (int)((TILE_W - 4 - 2 * TP) * f + 0.5f);
    show(u.barFill, w > 0);
    lv_obj_set_width(u.barFill, w > 0 ? w : 1);
    lv_obj_set_style_bg_color(u.barFill, c(t.barColor), 0);
  }
  setText(u.sub, t.sub, t.subColor);
  // Текст під смужкою або під значенням
  if (S.compact) lv_obj_set_y(u.sub, t.bar ? 62 : digits ? 56 : 54);
  else lv_obj_set_y(u.sub, t.bar ? 76 : digits ? 68 : 64);
}

void createMain() {
  S.scr = lv_obj_create(nullptr);
  lv_obj_remove_flag(S.scr, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(S.scr, c(col::FRAME_CALM), 0);
  S.topBox = box(S.scr, M, M, SW - 2 * M, TOP_H, col::CARD, 8);
  lv_obj_set_style_border_width(S.topBox, 2, 0);
  lv_obj_set_style_border_color(S.topBox, c(col::CARD_EDGE), 0);
  S.top = label(S.topBox, &inter_14_semi, col::MUTED);
  lv_obj_set_width(S.top, SW - 2 * M - 26 - 44 - 22);
  lv_obj_set_x(S.top, 10);
  baseline(S.top, TOP_BASE);
  S.clock = label(S.topBox, &inter_14_semi, col::TEXT);
  lv_obj_set_width(S.clock, 44);
  lv_obj_set_style_text_align(S.clock, LV_TEXT_ALIGN_RIGHT, 0);
  lv_obj_set_x(S.clock, SW - 2 * M - 10 - 44);
  baseline(S.clock, TOP_BASE);
  createWifi(S.wifi, S.topBox);
  int xs[2] = {M, M + TILE_W + GAP}, ys[2] = {TILE_Y0, TILE_Y0 + TILE_H + GAP};
  for (int i = 0; i < 4; i++) createTile(S.t[i], xs[i % 2], ys[i / 2]);
  S.bar = box(S.scr, M, SH - M - TOP_H, SW - 2 * M, TOP_H, col::CARD_LIGHT, 8);
  lv_obj_set_style_border_width(S.bar, 2, 0);
  lv_obj_set_style_clip_corner(S.bar, true, 0);
  S.barPast = box(S.bar, 0, 0, 1, TOP_H - 4, 0x000000, 0);
  lv_obj_set_style_bg_opa(S.barPast, 36, 0);  // ≈14 % — пройдена частина ледь темніша
  S.barCursor = box(S.bar, 0, 3, 3, TOP_H - 10, col::TEXT_DARK, 2);
  S.barFrom = label(S.bar, &inter_14_semi, col::TEXT_DARK);
  lv_obj_set_x(S.barFrom, 6);
  baseline(S.barFrom, TOP_BASE - 2);
  S.barTo = label(S.bar, &inter_14_semi, col::TEXT_DARK);
  lv_obj_set_width(S.barTo, 50);
  lv_obj_set_style_text_align(S.barTo, LV_TEXT_ALIGN_RIGHT, 0);
  lv_obj_set_x(S.barTo, BAR_IN - 6 - 50);
  baseline(S.barTo, TOP_BASE - 2);
  S.barMsg = label(S.bar, &inter_12_semi, col::MUTED);
  lv_obj_set_width(S.barMsg, BAR_IN);
  lv_obj_set_style_text_align(S.barMsg, LV_TEXT_ALIGN_CENTER, 0);
  baseline(S.barMsg, TOP_BASE - 3);
  lv_obj_add_flag(S.bar, LV_OBJ_FLAG_HIDDEN);
  S.compact = false;
  S.msgBox = box(S.scr, M, TILE_Y0, SW - 2 * M, SH - M - TILE_Y0, col::CARD, 10);
  S.msgTitle = wrapLabel(S.msgBox, &inter_18_semi, col::TEXT, SW - 2 * M - 28);
  lv_obj_set_pos(S.msgTitle, 14, 16);
  S.msgText = wrapLabel(S.msgBox, &inter_12, col::MUTED, SW - 2 * M - 28);
  lv_obj_set_pos(S.msgText, 14, 60);
}

// ── Екран 2: графік відключень — макет A (рішення власника 27.11.2026) ──
// Рядок згори як на основному екрані (черга, Wi-Fi, час), під ним до 4 блоків-проміжків від поточного:
// світло є — світла картка (як плитка «Світло» на основному екрані) з жовтою блискавкою в темній обвідці,
// немає — темно-червона з перекресленою; поточний обведено жовтим (на світлій) або білим (на червоній).
// У блоці — «14:00–18:00» і підпис «зараз · ще 2 г 45 хв» / «завтра · 2 год». Замість блоків — «Екстрені
// відключення» або «Даних немає».
constexpr Rgb OFF_BG = 0x3B1218, OFF_EDGE = 0x7A2530;
// Горизонтально — сіткою 2×2 (зліва направо, згори вниз)
constexpr int BLK_Y0 = M + TOP_H + GAP;          // 37
constexpr int BLK_H = (SH - M - BLK_Y0 - GAP) / 2;  // 96
constexpr int BLK_W = (SW - 2 * M - GAP) / 2;       // 151
// ⚡ поменше (15×19) для блоків
const lv_point_precise_t BOLT_S[] = {{11, 0}, {1, 11}, {8, 11}, {7, 18}, {15, 7}, {8, 7}, {11, 0}};
const lv_point_precise_t SLASH_S[] = {{0, 1}, {15, 19}};

struct BlockUi {
  lv_obj_t *box, *boltBg, *bolt, *slash, *time, *note;
};

struct MapUi {
  lv_obj_t *scr, *topBox, *title, *clock, *msgBox, *message;
  BlockUi b[outage::ROWS];
  WifiUi wifi;
} G;

void createMap() {
  G.scr = lv_obj_create(nullptr);
  lv_obj_remove_flag(G.scr, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(G.scr, c(col::FRAME_CALM), 0);
  // рядок згори — у тих самих пікселях, що й на основному екрані (свайп без зсуву)
  G.topBox = box(G.scr, M, M, SW - 2 * M, TOP_H, col::CARD, 8);
  lv_obj_set_style_border_width(G.topBox, 2, 0);
  lv_obj_set_style_border_color(G.topBox, c(col::CARD_EDGE), 0);
  G.title = label(G.topBox, &inter_14_semi, col::TEXT);
  lv_obj_set_x(G.title, 10);
  baseline(G.title, TOP_BASE);
  G.clock = label(G.topBox, &inter_14_semi, col::TEXT);
  lv_obj_set_width(G.clock, 44);
  lv_obj_set_style_text_align(G.clock, LV_TEXT_ALIGN_RIGHT, 0);
  lv_obj_set_x(G.clock, SW - 2 * M - 10 - 44);
  baseline(G.clock, TOP_BASE);
  createWifi(G.wifi, G.topBox);
  for (int k = 0; k < outage::ROWS; k++) {
    BlockUi& u = G.b[k];
    u.box = box(G.scr, M + (k % 2) * (BLK_W + GAP), BLK_Y0 + (k / 2) * (BLK_H + GAP), BLK_W, BLK_H, col::CARD, 10);
    lv_obj_set_style_border_width(u.box, 2, 0);
    u.boltBg = line(u.box, BOLT_S, 7, 4, col::TEXT_DARK);
    u.bolt = line(u.box, BOLT_S, 7, 2, col::BOLT);
    u.slash = line(u.box, SLASH_S, 2, 2, col::ALERT_RED);
    for (lv_obj_t* o : {u.boltBg, u.bolt, u.slash}) lv_obj_set_pos(o, 10, 10);
    u.time = label(u.box, &inter_18_semi, col::TEXT);
    lv_obj_set_x(u.time, 10);
    baseline(u.time, 54);
    u.note = label(u.box, &inter_12, col::MUTED);
    lv_obj_set_width(u.note, BLK_W - 4 - 20);
    lv_obj_set_x(u.note, 10);
    baseline(u.note, 74);
  }
  G.msgBox = box(G.scr, M, BLK_Y0, SW - 2 * M, SH - M - BLK_Y0, col::CARD, 10);
  lv_obj_set_style_border_width(G.msgBox, 2, 0);
  lv_obj_set_style_border_color(G.msgBox, c(col::CARD_EDGE), 0);
  G.message = wrapLabel(G.msgBox, &inter_18_semi, col::MUTED, SW - 2 * M - 32);
  lv_obj_set_style_text_align(G.message, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_pos(G.message, 14, 80);
}

// ── Налаштування ──
struct StepUi {
  lv_obj_t *dot, *mark, *text;
};
struct SetupUi {
  lv_obj_t *scr, *card, *title, *hint, *qr, *net, *note;
  StepUi st[4];
} P;

void createSetup() {
  // Горизонтально: ліворуч — назва й QR-код мережі, праворуч — підказка, 4 кроки й примітка
  P.scr = lv_obj_create(nullptr);
  lv_obj_remove_flag(P.scr, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(P.scr, c(SETUP_FRAME), 0);
  P.card = box(P.scr, M, M, SW - 2 * M, SH - 2 * M, col::CARD, 10);
  constexpr int RX = 136, RW = SW - 2 * M - RX - 10;  // права колонка
  P.title = label(P.card, &inter_14_semi, col::TEXT);
  lv_obj_set_x(P.title, 12);
  baseline(P.title, 22);
  lv_label_set_text(P.title, "Налаштування");
  // QR-код мережі: стандартний формат Wi-Fi, телефон підключається сам
  P.qr = lv_qrcode_create(P.card);
  lv_qrcode_set_size(P.qr, 100);
  lv_qrcode_set_dark_color(P.qr, lv_color_black());
  lv_qrcode_set_light_color(P.qr, lv_color_white());
  const char* data = "WIFI:T:nopass;S:" SETUP_AP_SSID ";;";
  lv_qrcode_update(P.qr, data, strlen(data));
  lv_obj_set_style_border_color(P.qr, lv_color_white(), 0);
  lv_obj_set_style_border_width(P.qr, 6, 0);
  lv_obj_set_pos(P.qr, 12, 34);
  P.net = wrapLabel(P.card, &inter_11, col::MUTED, 112);
  lv_label_set_text(P.net, "Мережа " SETUP_AP_SSID " · без пароля");
  lv_obj_set_style_text_align(P.net, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_pos(P.net, 12, 152);
  P.hint = wrapLabel(P.card, &inter_11, col::MUTED, RW);
  lv_obj_set_pos(P.hint, RX, 10);
  lv_label_set_text(P.hint, "Наведіть камеру телефона на код, щоб підключитися до табло");
  for (int i = 0; i < 4; i++) {
    StepUi& s = P.st[i];
    int y = 54 + i * 22;
    s.dot = box(P.card, RX, y, 16, 16, col::CARD, 8);
    lv_obj_set_style_border_width(s.dot, 2, 0);
    s.mark = line(s.dot, CHECK, 3, 2, col::TEXT_DARK);  // галочка (у шрифті символу ✓ немає)
    lv_obj_set_pos(s.mark, 0, 0);
    s.text = label(P.card, &inter_11, col::TEXT);
    lv_obj_set_width(s.text, RW - 24);
    lv_obj_set_x(s.text, RX + 24);
    baseline(s.text, y + 13);
  }
  P.note = wrapLabel(P.card, &inter_10, col::DIM, RW);
  lv_obj_set_pos(P.note, RX, 148);
}

void applyStep(StepUi& s, const Step& st) {
  Rgb ring = col::BORDER, fill = col::CARD, text = col::DIM;
  bool mark = false;
  switch (st.state) {
    case Step::Pending: break;
    case Step::Active: ring = col::ALERT_YELLOW; text = col::TEXT; break;
    case Step::Done: ring = fill = col::SOC_GREEN; text = col::TEXT; mark = true; break;
    case Step::Error: ring = fill = col::WARN; text = col::WARN; break;
  }
  lv_obj_set_style_border_color(s.dot, c(ring), 0);
  lv_obj_set_style_bg_color(s.dot, c(fill), 0);
  show(s.mark, mark);
  setText(s.text, st.text, text);
}
}  // namespace

// Екрани створюються, коли знадобляться: у режимі налаштування — лише екран налаштування, у робочому — плитки
// й (за потреби) графік. Так у запасі LVGL лишається місце.
void begin() {}

void memoryStats(unsigned* usedKb, unsigned* totalKb) {
  lv_mem_monitor_t mon;
  lv_mem_monitor(&mon);
  *usedKb = (unsigned)((mon.total_size - mon.free_size) / 1024);
  *totalKb = (unsigned)(mon.total_size / 1024);
}

// У запасі LVGL одночасно лише один із двох робочих екранів (плитки або графік): старий видаляємо ДО створення
// нового, через порожній проміжний екран — так пік пам'яті не перевищує більшого з двох.
lv_obj_t* blankScr = nullptr;

template <class Old>
void dropScreen(Old& old) {
  if (!old.scr) return;
  blankScr = lv_obj_create(nullptr);
  lv_screen_load(blankScr);
  lv_obj_delete(old.scr);
  old = Old{};
}

void loadScreen(lv_obj_t* scr) {
  if (lv_screen_active() == scr) return;
  lv_screen_load(scr);
  if (blankScr) {
    lv_obj_delete(blankScr);
    blankScr = nullptr;
  }
}

// Плитки повної висоти або нижчі (коли внизу смужка проміжку): розміри й вертикаль вмісту
void layoutTiles(bool compact) {
  if (S.compact == compact) return;
  S.compact = compact;
  int h = compact ? TILE_H_COMPACT : TILE_H;
  for (int i = 0; i < 4; i++) {
    TileUi& u = S.t[i];
    lv_obj_set_height(u.box, h);
    lv_obj_set_y(u.box, i / 2 ? TILE_Y0 + h + GAP : TILE_Y0);
    baseline(u.title, compact ? 19 : 21);
    for (lv_obj_t* o : {u.boltBg, u.bolt, u.slash}) lv_obj_set_y(o, compact ? 6 : 8);
    baseline(u.big, compact ? 50 : 60);
    baseline(u.unit, compact ? 50 : 60);
    baseline(u.text, compact ? 47 : 56);
    lv_obj_set_y(u.bar, compact ? 54 : 66);
  }
}

void showBar(const outage::Bar& b, Rgb frame) {
  for (lv_obj_t* o : {S.barPast, S.barCursor, S.barFrom, S.barTo}) show(o, !b.message);
  show(S.barMsg, b.message);
  if (b.message) {
    // напис: нейтральна смужка як рядок згори; екстрені — червона
    Rgb bg = b.light ? col::CARD : col::FRAME_RED;
    lv_obj_set_style_bg_color(S.bar, c(bg), 0);
    lv_obj_set_style_border_color(S.bar, c(b.light ? col::CARD_EDGE : frame == col::FRAME_RED ? col::CARD_LIGHT : bg), 0);
    setText(S.barMsg, b.text, b.light ? col::MUTED : 0xFFFFFF);
    return;
  }
  Rgb bg = b.light ? col::CARD_LIGHT : col::FRAME_RED;
  Rgb fg = b.light ? col::TEXT_DARK : 0xFFFFFF;
  lv_obj_set_style_bg_color(S.bar, c(bg), 0);
  // червона смужка на червоній рамці тривоги — з білою обвідкою, інакше зливається
  lv_obj_set_style_border_color(S.bar, c(!b.light && frame == col::FRAME_RED ? col::CARD_LIGHT : bg), 0);
  float f = b.frac < 0 ? 0 : b.frac > 1 ? 1 : b.frac;
  int x = (int)((BAR_IN - 3) * f + 0.5f);
  lv_obj_set_width(S.barPast, x + 1);
  lv_obj_set_x(S.barCursor, x);
  lv_obj_set_style_bg_color(S.barCursor, c(fg), 0);
  setText(S.barFrom, b.from, fg);
  setText(S.barTo, b.to, fg);
}

void showTiles(const tiles::Model& m, const outage::Bar& bar) {
  if (!S.scr) {
    dropScreen(G);
    createMain();
  }
  bool withBar = bar.show && !m.message;
  layoutTiles(withBar);
  show(S.bar, withBar);
  if (withBar) showBar(bar, m.frame);
  lv_obj_set_style_bg_color(S.scr, c(m.frame), 0);
  // Довга назва тривоги («Дронова небезпека · з 10:02») — дрібнішим шрифтом, щоб влізла поруч із годинником
  constexpr int TOP_W = SW - 2 * M - 26 - 44 - 22;  // ширина мітки (до розкладки LVGL get_width ще 0)
  const lv_font_t* tf = textWidth(m.top, &inter_14_semi) <= TOP_W   ? &inter_14_semi
                        : textWidth(m.top, &inter_12_semi) <= TOP_W ? &inter_12_semi
                                                                    : &inter_11;
  if (lv_obj_get_style_text_font(S.top, LV_PART_MAIN) != tf) {
    lv_obj_set_style_text_font(S.top, tf, 0);
    baseline(S.top, TOP_BASE);
  }
  setText(S.top, m.top, m.topColor);
  setText(S.clock, m.clock, col::TEXT);
  // Значок — ліворуч від годинника (годинник вирівняний праворуч)
  applyWifi(S.wifi, m.wifi, SW - 2 * M - 10 - textWidth(m.clock, &inter_14_semi) - 6 - 4, 4);
  const tiles::Tile* ts[4] = {&m.light, &m.soc, &m.load, &m.batt};
  for (int i = 0; i < 4; i++) {
    show(S.t[i].box, !m.message);
    if (!m.message) applyTile(S.t[i], *ts[i]);
  }
  show(S.msgBox, m.message);
  if (m.message) {
    setText(S.msgTitle, m.msgTitle, m.msgTitleColor);
    setText(S.msgText, m.msgText, col::MUTED);
  }
  loadScreen(S.scr);
}

void showMap(const outage::MapModel& m, tiles::Wifi wifi) {
  if (!G.scr) {
    dropScreen(S);
    createMap();
  }
  lv_obj_set_style_bg_color(G.scr, c(m.frame), 0);
  setText(G.title, m.title, col::TEXT);
  setText(G.clock, m.clock, col::TEXT);
  applyWifi(G.wifi, wifi, SW - 2 * M - 10 - textWidth(m.clock, &inter_14_semi) - 6 - 4, 4);  // як на основному
  bool rows = m.kind == outage::MapKind::Rows;
  for (int k = 0; k < outage::ROWS; k++) {
    BlockUi& u = G.b[k];
    bool on = rows && k < m.count;
    show(u.box, on);
    if (!on) continue;
    const outage::Row& r = m.rows[k];
    lv_obj_set_style_bg_color(u.box, c(r.light ? col::CARD_LIGHT : OFF_BG), 0);
    Rgb edge = r.light ? (r.current ? col::BOLT : col::CARD_LIGHT) : (r.current ? col::TEXT : OFF_EDGE);
    lv_obj_set_style_border_color(u.box, c(edge), 0);
    lv_obj_set_style_line_color(u.bolt, c(r.light ? col::BOLT : col::ALERT_RED), 0);
    show(u.boltBg, r.light);
    show(u.slash, !r.light);
    setText(u.time, r.text, r.light ? col::TEXT_DARK : col::ALERT_RED);
    setText(u.note, r.note, r.light ? col::TEXT_DARK2 : col::MUTED);
    // без підпису — час по центру блока
    show(u.note, r.note[0] != 0);
    baseline(u.time, r.note[0] ? 54 : 62);
  }
  show(G.msgBox, !rows);
  if (m.kind == outage::MapKind::Emergency) setText(G.message, "Екстрені відключення", col::ALERT_RED);
  else if (m.kind == outage::MapKind::NoData) setText(G.message, "Даних немає", col::MUTED);
  loadScreen(G.scr);
}

void showSetup(const SetupView& v) {
  if (!P.scr) createSetup();
  applyStep(P.st[0], v.wifi);
  applyStep(P.st[1], v.logger);
  applyStep(P.st[2], v.region);
  applyStep(P.st[3], v.outage);
  setText(P.note, v.note, col::DIM);
  if (lv_screen_active() != P.scr) lv_screen_load(P.scr);
}

}  // namespace ui
