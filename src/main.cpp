// Автономне міні-табло Deye: NiceMCU-32S-DEV 2.8IPS. Див. docs/PLAN.md.
//   Режим налаштування — немає налаштувань або утримали BOOT 5 с: точка доступу Deye-Setup + сторінка для телефона.
//   Робочий режим — плитки: світло, заряд, споживання, батарея; тривога — якщо задано регіон.
#include <Arduino.h>
#include <StreamString.h>
#include <WebServer.h>
#include <esp_attr.h>
#include <esp_heap_caps.h>
#include <esp_task_wdt.h>
#include <lvgl.h>

#include "discovery.h"
#include "board.h"
#include "config.h"
#include "event_log.h"
#include "kyiv_time.h"
#include "monitor.h"
#include "outage.h"
#include "net.h"
#include "portal.h"
#include "settings.h"
#include "tiles.h"
#include "ui.h"

namespace {
// Прапорець «після перезапуску — у налаштування» переживає програмний перезапуск
constexpr uint32_t SETUP_MAGIC = 0x5E7AB00D;
RTC_NOINIT_ATTR uint32_t setupFlag;

bool setupMode = false;
bool panelOk = false;
bool hasOutage = false;   // налаштовано графік відключень — є екран 2
bool mapShown = false;
uint32_t mapOpenedMs = 0;
WebServer logServer(LOG_HTTP_PORT);

void enterSetupAfterRestart() {
  setupFlag = SETUP_MAGIC;
  evlog::add("BOOT утримано — перезапуск у режим налаштування");
  delay(200);
  ESP.restart();
}

// BOOT (GPIO0) утримано SETUP_HOLD_MS → режим налаштування (збережене лишається — можна змінити одне поле).
// Уже в режимі налаштування ще раз утримати BOOT → стерти все й почати з нуля (як нове табло, 27.11.2026).
void handleButton() {
  static uint32_t downSince = 0;
  static bool fired = false;
  static bool released = false;  // кнопку вже відпускали після старту: якщо BOOT ще тримають після входу
                                 // в налаштування, це не має стерти все
  if (digitalRead(SETUP_BUTTON_PIN) == LOW) {
    if (!downSince) downSince = millis();
    if (released && !fired && millis() - downSince > SETUP_HOLD_MS) {
      fired = true;
      if (!setupMode) {
        enterSetupAfterRestart();
      } else {
        settings::erase();
        evlog::add("BOOT утримано в режимі налаштування — усе стерто, перезапуск");
        delay(200);
        ESP.restart();
      }
    }
  } else {
    released = true;
    fired = false;
    downSince = 0;
  }
}

void handleSerial() {
  static char line[32];
  static size_t n = 0;
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch != '\n' && ch != '\r') {
      if (n < sizeof line - 1) line[n++] = ch;
      continue;
    }
    line[n] = 0;
    n = 0;
    if (!strcmp(line, "log")) evlog::dump(Serial);
    else if (!strcmp(line, "setup")) {
      setupFlag = SETUP_MAGIC;
      evlog::add("Команда setup — перезапуск у режим налаштування");
      delay(200);
      ESP.restart();
    }
    else if (*line) Serial.println("Команди: log, setup");
  }
}

// Свайп справа наліво — екран 2 (графік), зліва направо — назад. Дотик на екрані 2 відкладає авто-повернення.
void handleTouch() {
  static uint32_t lastRead = 0;
  static bool down = false;
  static int x0 = 0, x1 = 0;
  if (!hasOutage || millis() - lastRead < 20) return;
  lastRead = millis();
  board::Touch t;
  if (!board::readTouch(&t)) return;
  if (t.pressed) {
    if (!down) x0 = t.x;
    x1 = t.x;
    down = true;
    if (mapShown) mapOpenedMs = millis();
    return;
  }
  if (!down) return;
  down = false;
  int dx = x1 - x0;
  if (dx <= -SWIPE_MIN_PX && !mapShown) {
    mapShown = true;
    mapOpenedMs = millis();
  } else if (dx >= SWIPE_MIN_PX && mapShown) {
    mapShown = false;
  }
}

int brightness() {
  if (!net::timeValid()) return DAY_BRIGHTNESS;
  int h = kt::toLocal(net::now()).hour;
  bool night = NIGHT_START_HOUR <= NIGHT_END_HOUR ? (h >= NIGHT_START_HOUR && h < NIGHT_END_HOUR)
                                                  : (h >= NIGHT_START_HOUR || h < NIGHT_END_HOUR);
  return night ? NIGHT_BRIGHTNESS : DAY_BRIGHTNESS;
}

void startLogServer() {
  logServer.on("/log", HTTP_GET, [] {
    StreamString out;
    evlog::dump(out);
    logServer.sendHeader("Cache-Control", "no-store");
    logServer.send(200, "text/plain; charset=utf-8", static_cast<const String&>(out));
  });
  logServer.on("/", HTTP_GET, [] {
    logServer.send(200, "text/plain; charset=utf-8",
                   "Табло Deye " FW_VERSION ". Журнал: /log. Налаштування: утримайте BOOT 5 с.\n");
  });
  logServer.begin();
}
}  // namespace

void setup() {
  Serial.begin(115200);
  evlog::add("Старт табло %s, перезапуск: %s (%d)", FW_VERSION, evlog::resetReasonText(), (int)esp_reset_reason());
  evlog::crashBegin();
  pinMode(SETUP_BUTTON_PIN, INPUT_PULLUP);

  // Сторожовий таймер головного циклу: зависання → перезапуск
  esp_task_wdt_config_t wdt = {30000, 0, true};
  if (esp_task_wdt_reconfigure(&wdt) != ESP_OK) esp_task_wdt_init(&wdt);
  esp_task_wdt_add(nullptr);

  panelOk = board::begin();
  if (panelOk) {
    ui::begin();
    lv_timer_handler();
    board::backlight(DAY_BRIGHTNESS);
  } else {
    evlog::add("Екран не запустився");
  }

  settings::Config cfg = settings::load();
  bool forced = setupFlag == SETUP_MAGIC;
  setupFlag = 0;
  setupMode = forced || !cfg.complete();
  if (setupMode) {
    evlog::add("Режим налаштування (%s)", forced ? "BOOT" : "налаштувань немає");
    portal::begin(cfg);
  } else {
    char loggerName[24];
    if (cfg.loggerSn == disc::MODBUS_TCP) snprintf(loggerName, sizeof loggerName, "Modbus TCP");
    else snprintf(loggerName, sizeof loggerName, "%lu", (unsigned long)cfg.loggerSn);
    evlog::add("Логер %s, тривоги: %s", loggerName, cfg.regionId.length() ? cfg.regionName.c_str() : "вимкнено");
    hasOutage = cfg.outProvider.length() > 0;
    net::beginStation(cfg.ssid, cfg.pass);
    monitor::begin(cfg);
    startLogServer();
  }
}

void loop() {
  esp_task_wdt_reset();
  handleSerial();
  handleButton();
  static uint32_t lastUi = 0;
  if (setupMode) {
    portal::loop();
    if (panelOk && millis() - lastUi > 250) {
      lastUi = millis();
      ui::showSetup(portal::view());
    }
  } else {
    net::loop();
    logServer.handleClient();
    handleTouch();
    if (mapShown && millis() - mapOpenedMs > MAP_RETURN_SECONDS * 1000UL) mapShown = false;
    static bool wasMap = false;
    if (panelOk && (millis() - lastUi > 1000 || wasMap != mapShown)) {
      lastUi = millis();
      wasMap = mapShown;
      tiles::Model m = tiles::build(monitor::snapshot());
      // Графік потрібен обом екранам: другому — рядки, основному — смужка поточного проміжку внизу
      static outage::Schedule sch;  // ~200 Б, не на стеку циклу
      String group;
      outage::Fetch fetch = outage::Fetch::Pending;
      bool hasGroup = monitor::outageSnapshot(&sch, &group, &fetch);
      static outage::MapModel map;  // ~400 Б
      map = outage::buildMap(sch.valid ? &sch : nullptr, group.c_str(), net::timeValid() ? net::now() : 0, m.frame,
                             OUTAGE_STALE_HOURS * 3600);
      if (mapShown) {
        ui::showMap(map, m.wifi);
      } else {
        // графік налаштовано — смужка завжди на місці (без стрибка плиток), до відповіді — з написом
        ui::showTiles(m, hasGroup ? outage::statusBar(map, fetch) : outage::Bar());
      }
      static int lastBl = -1;
      int bl = brightness();
      if (bl != lastBl) {
        board::backlight(bl);
        lastBl = bl;
      }
    }
  }
  if (panelOk) lv_timer_handler();
  // Пам'ять у журнал: через 1 хв після старту й далі щогодини
  static uint32_t lastMem = 0;
  if ((lastMem == 0 && millis() > 60000UL) || (lastMem && millis() - lastMem > 3600000UL)) {
    lastMem = millis();
    unsigned used = 0, total = 0;
    if (panelOk) ui::memoryStats(&used, &total);
    evlog::add("Пам'ять: вільно %u КБ, блок %u КБ, мін %u КБ; LVGL %u/%u КБ", (unsigned)(ESP.getFreeHeap() / 1024),
               (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) / 1024),
               (unsigned)(ESP.getMinFreeHeap() / 1024), used, total);
  }
  delay(5);
}
