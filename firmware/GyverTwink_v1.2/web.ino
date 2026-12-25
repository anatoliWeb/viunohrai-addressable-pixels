// Веб-интерфейс: страница вшита в прошивку (web_page.h, gzip), управление - JSON API (docs/WEB_API.md).
// Использует встроенный ESP8266WebServer: без внешних библиотек, на ядрах 2.7.x и 3.x.
//
// Защита: все изменяющие запросы (POST) обязаны нести заголовок X-Requested-With: GyverTwink.
// Чужая страница в браузере не может отправить такой запрос (нужен CORS-предзапрос, устройство на него не отвечает),
// поэтому открытый в браузере сайт не сможет управлять гирляндой в вашей сети.

#define WEB_HDR "X-Requested-With"
#define WEB_HDR_VAL "GyverTwink"
#define WEB_TOKEN "X-GT-Token"
#define MDNS_NAME "gyvertwink"

static void webJson(int code, const char* json) {
  webServer.sendHeader("Cache-Control", "no-store");
  webServer.send(code, "application/json", json);
}

static void webError(int code, const char* what) {
  char b[80];
  snprintf(b, sizeof(b), "{\"error\":\"%s\"}", what);
  webJson(code, b);
}

// проверка токена (guard.ino): true - можно. Нет токена или он неверный - 401, адрес заблокирован за подбор - 429
static bool webAuth() {
  if (!guardOn()) return true;
  String t = webServer.header(WEB_TOKEN);
  byte r = guardVerify((uint32_t)webServer.client().remoteIP(), t.c_str());
  if (r == 0) return true;
  if (r == 2) {
    webServer.sendHeader("Retry-After", "60");
    webError(429, "locked");
  } else {
    webError(401, "auth");
  }
  return false;
}

// только запросы нашей страницы (и с токеном, если он включён)
static bool webAllowed() {
  if (webServer.header(WEB_HDR) != WEB_HDR_VAL) {
    webError(403, "forbidden");
    return false;
  }
  return webAuth();
}

// аргумент-число: 1 - принят, 0 - его нет в запросе, -1 - не число или вне диапазона
static int webArgInt(const char* name, long lo, long hi, long& v) {
  if (!webServer.hasArg(name)) return 0;
  String s = webServer.arg(name);
  if (s.length() == 0 || s.length() > 6) return -1;
  for (unsigned i = 0; i < s.length(); i++) {
    if (s[i] < '0' || s[i] > '9') return -1;
  }
  v = s.toInt();
  return (v < lo || v > hi) ? -1 : 1;
}

// аргумент со знаком: 1 - принят, 0 - его нет в запросе, -1 - не число или вне диапазона
static int webArgSigned(const char* name, long lo, long hi, long& v) {
  if (!webServer.hasArg(name)) return 0;
  String s = webServer.arg(name);
  unsigned i = (s.length() > 0 && s[0] == '-') ? 1 : 0;
  if (s.length() == i || s.length() > 7) return -1;
  for (unsigned k = i; k < s.length(); k++) {
    if (s[k] < '0' || s[k] > '9') return -1;
  }
  v = s.toInt();
  return (v < lo || v > hi) ? -1 : 1;
}

static void webSendState() {
  char b[340];
  snprintf(b, sizeof(b),
           "{\"fw\":\"%s\",\"ledAm\":%u,\"ledMax\":%d,\"power\":%d,\"bright\":%u,\"auto\":%d,\"rnd\":%d,\"period\":%u,"
           "\"offOn\":%d,\"offMin\":%u,\"maxMa\":%u,\"cur\":%u,\"count\":%d,\"heap\":%u,\"order\":%u,\"zonesMode\":%u}",
           FW_VERSION, (unsigned)cfg.ledAm, LED_MAX, cfg.power ? 1 : 0, (unsigned)cfg.bright, cfg.autoCh ? 1 : 0,
           cfg.rndCh ? 1 : 0, (unsigned)cfg.prdCh, cfg.turnOff ? 1 : 0, (unsigned)cfg.offTmr, (unsigned)pwr.maxMa,
           (unsigned)(forceTmr.state() ? forceEff : curEff), EFFECT_COUNT, (unsigned)ESP.getFreeHeap(), (unsigned)colorOrder.order,
           (unsigned)zonesCfg.mode);
  webJson(200, b);
}

// налаштування інтервалу й кольорів є лише в ефектів 30 і 31
static MeteorCfg* webMeteorCfg(byte n) {
  if (n == EXT2_BASE + FX2_COMET_DOWN) return &meteorCfg[0];
  if (n == EXT2_BASE + FX2_COMET_UP) return &meteorCfg[1];
  return nullptr;
}

// colors: rrggbb по кольорах поспіль, порожній рядок - веселка; повертає як webArgInt
static int webArgColors(MeteorCfg& out) {
  if (!webServer.hasArg("colors")) return 0;
  String s = webServer.arg("colors");
  if (s.length() % 6 || s.length() > METEOR_COLORS * 6) return -1;
  for (unsigned i = 0; i < s.length(); i++) {
    char ch = s[i];
    int v = ch >= '0' && ch <= '9' ? ch - '0' : ch >= 'a' && ch <= 'f' ? ch - 'a' + 10 : ch >= 'A' && ch <= 'F' ? ch - 'A' + 10 : -1;
    if (v < 0) return -1;
    byte& target = out.col[i / 6][i / 2 % 3];
    target = i % 2 ? target | v : v << 4;
  }
  out.count = s.length() / 6;
  return 1;
}

static void webSendEffect(byte n) {
  char b[260];
  int len = snprintf(b, sizeof(b), "{\"n\":%u,\"fav\":%d,\"scale\":%u,\"speed\":%u", (unsigned)n, effAt(n).fav ? 1 : 0,
                     (unsigned)effAt(n).scale, (unsigned)effAt(n).speed);
  if (n == FIRE2_EFF) {   // у «Огня v2» ещё три параметра формы и цвета шести уровней жара (cols - 18 байт в hex: rrggbb по уровням)
    len += snprintf(b + len, sizeof(b) - len, ",\"shape\":%u,\"sparks\":%u,\"flicker\":%u,\"cols\":\"", (unsigned)fire2.shape,
                    (unsigned)fire2.sparks, (unsigned)fire2.flicker);
    for (byte l = 0; l < FIRE2_LEVELS; l++) len += snprintf(b + len, sizeof(b) - len, "%02x%02x%02x", fire2.col[l][0], fire2.col[l][1], fire2.col[l][2]);
    len += snprintf(b + len, sizeof(b) - len, "\"");
  }
  if (const MeteorCfg* m = webMeteorCfg(n)) {
    len += snprintf(b + len, sizeof(b) - len, ",\"interval\":%u,\"colors\":\"", (unsigned)m->interval);
    for (byte k = 0; k < min((int)m->count, METEOR_COLORS); k++) len += snprintf(b + len, sizeof(b) - len, "%02x%02x%02x", m->col[k][0], m->col[k][1], m->col[k][2]);
    len += snprintf(b + len, sizeof(b) - len, "\"");
  }
  snprintf(b + len, sizeof(b) - len, "}");
  webJson(200, b);
}

// ---------- расписание и время (schedule.ino) ----------
static void webSendSchedule() {
  char b[300];
  int onAt, offAt;
  schedToday(onAt, offAt);
  static const char* const src[] = {"none", "ntp", "manual"};
  snprintf(b, sizeof(b),
           "{\"en\":%d,\"tz\":%d,\"lat\":%d,\"lon\":%d,\"days\":%u,\"onT\":%u,\"onV\":%d,\"offT\":%u,\"offV\":%d,"
           "\"synced\":%d,\"src\":\"%s\",\"utc\":%lu,\"onAt\":%d,\"offAt\":%d}",
           sched.en ? 1 : 0, sched.tz, sched.lat, sched.lon, (unsigned)sched.days, (unsigned)sched.onT, sched.onV,
           (unsigned)sched.offT, sched.offV, timeValid() ? 1 : 0, src[timeSource()], timeValid() ? (unsigned long)GT_NOW() : 0ul,
           onAt, offAt);
  webJson(200, b);
}

static void handleScheduleGet() {
  if (!webAuth()) return;
  webSendSchedule();
}

// поле расписания: если есть в запросе - проверить и записать в cur; false - ошибка уже отправлена
static bool webSchedArg(const char* name, long lo, long hi, long& cur) {
  long v;
  int r = webArgSigned(name, lo, hi, v);
  if (r < 0) {
    webError(400, name);
    return false;
  }
  if (r > 0) cur = v;
  return true;
}

// POST /api/schedule: любые из en 0/1, tz (минуты), lat и lon (сотые доли градуса), days (маска 0-127),
// onT и offT (0 - время, 1 - закат, 2 - рассвет), onV и offV (минуты суток или смещение в минутах). Всё или ничего.
static void handleSchedulePost() {
  if (!webAllowed()) return;
  long en = sched.en, tz = sched.tz, lat = sched.lat, lon = sched.lon, days = sched.days;
  long onT = sched.onT, offT = sched.offT, onV = sched.onV, offV = sched.offV;
  if (!webSchedArg("en", 0, 1, en) || !webSchedArg("tz", -720, 840, tz) || !webSchedArg("lat", -9000, 9000, lat) ||
      !webSchedArg("lon", -18000, 18000, lon) || !webSchedArg("days", 0, 127, days) || !webSchedArg("onT", 0, 2, onT) ||
      !webSchedArg("offT", 0, 2, offT) || !webSchedArg("onV", -1439, 1439, onV) || !webSchedArg("offV", -1439, 1439, offV)) {
    return;
  }
  if (!schedValueOk(onT, onV)) {
    webError(400, "onV");
    return;
  }
  if (!schedValueOk(offT, offV)) {
    webError(400, "offV");
    return;
  }
  sched.en = en;
  sched.tz = tz;
  sched.lat = lat;
  sched.lon = lon;
  sched.days = days;
  sched.onT = onT;
  sched.offT = offT;
  sched.onV = onV;
  sched.offV = offV;
  schedChanged();
  webSendSchedule();
}

// POST /api/time: unix - время UTC в секундах (страница берёт его у телефона или компьютера)
static void handleTimePost() {
  if (!webAllowed()) return;
  String s = webServer.arg("unix");
  uint64_t t = 0;
  bool ok = webServer.hasArg("unix") && s.length() > 0 && s.length() <= 10;
  for (unsigned i = 0; ok && i < s.length(); i++) {
    ok = s[i] >= '0' && s[i] <= '9';
    t = t * 10 + (s[i] - '0');
  }
  if (!ok || t < TIME_VALID_MIN || t > TIME_VALID_MAX) {
    webError(400, "unix");
    return;
  }
  timeSet((uint32_t)t);
  webSendSchedule();
}

// ---------- защита токеном (guard.ino) ----------
// on - защита включена; ok - токен из запроса подходит (или защиты нет); locked - адрес заблокирован за подбор;
// win - окно обслуживания открыто (задать/сменить/снять токен можно только в нём); udpLock - команды записи по UDP закрыты
static void webSendAuth(byte r) {
  char b[110];
  snprintf(b, sizeof(b), "{\"on\":%d,\"ok\":%d,\"locked\":%d,\"win\":%d,\"udpLock\":%d,\"min\":%d,\"max\":%d}", guardOn() ? 1 : 0, r == 0 ? 1 : 0,
           r == 2 ? 1 : 0, otaOpen() ? 1 : 0, guard.udpOpen ? 0 : 1, TOKEN_MIN, TOKEN_MAX);
  webJson(200, b);
}

// GET /api/auth открыт: страница по нему узнаёт, нужен ли вход
static void handleAuthGet() {
  webSendAuth(guardVerify((uint32_t)webServer.client().remoteIP(), webServer.header(WEB_TOKEN).c_str()));
}

// POST /api/auth: token - новый токен (пустой - снять защиту; только при открытом окне обслуживания, оно после этого закрывается);
// udpLock - 1 закрыть команды записи по UDP, 0 открыть (нужен токен, если защита включена). Всё или ничего.
// В ответе ok = 1: запрос выполнен (токен нового запроса страница проверит сама через GET /api/auth).
static void handleAuthPost() {
  if (webServer.header(WEB_HDR) != WEB_HDR_VAL) {
    webError(403, "forbidden");
    return;
  }
  bool hasTok = webServer.hasArg("token"), hasUdp = webServer.hasArg("udpLock");
  if (!hasTok && !hasUdp) {
    webError(400, "token");
    return;
  }
  String t = webServer.arg("token");
  if (hasTok && t.length() > 0 && !guardTokenValid(t.c_str())) {
    webError(400, "token");
    return;
  }
  long udp = 0;
  if (hasUdp && webArgInt("udpLock", 0, 1, udp) <= 0) {
    webError(400, "udpLock");
    return;
  }
  if (hasTok) {
    if (!otaOpen()) {   // менять токен можно только рядом с гирляндой
      webError(403, "window");
      return;
    }
  } else if (!webAuth()) {
    return;
  }
  if (hasTok) guardSet(t.c_str());
  if (hasUdp) guard.udpOpen = !udp;
  EEguard.update();
  if (hasTok) otaCloseWindow();
  webSendAuth(0);
}

static void handleRoot() {
  webServer.sendHeader("Content-Encoding", "gzip");
  webServer.sendHeader("Cache-Control", "no-cache");
  webServer.send_P(200, "text/html", (PGM_P)WEB_PAGE_GZ, WEB_PAGE_GZ_LEN);
}

static void handleState() {
  if (!webAuth()) return;
  webSendState();
}

// POST /api/set: любые из power, bright, auto, rnd, period, offOn, offMin, maxMa, ledAm, order (порядок цветов ленты 0-5, см. types.h).
// Сначала проверяются все значения, и только потом применяются: неверный запрос ничего не меняет.
static void handleSet() {
  if (!webAllowed()) return;
  struct Item {
    const char* name;
    long lo, hi;
  };
  static const Item items[] = {
    {"ledAm", 1, LED_MAX}, {"power", 0, 1},    {"bright", 0, 255},  {"auto", 0, 1},   {"rnd", 0, 1},
    {"period", 1, 255},    {"offOn", 0, 1},    {"offMin", 1, 250},  {"maxMa", 0, 25500}, {"order", 0, ORDER_COUNT - 1},
  };
  const int count = sizeof(items) / sizeof(items[0]);
  long val[sizeof(items) / sizeof(items[0])];
  bool has[sizeof(items) / sizeof(items[0])];
  bool any = false;
  for (int i = 0; i < count; i++) {
    int r = webArgInt(items[i].name, items[i].lo, items[i].hi, val[i]);
    if (r < 0) {
      webError(400, items[i].name);
      return;
    }
    has[i] = r > 0;
    any |= has[i];
  }
  if (any) settingsTouch();
  if (has[0]) setLedAmount(val[0]);
  if (has[1]) setPower(val[1]);
  if (has[2]) setBright(val[2]);
  if (has[3]) setAutoSwitch(val[3]);
  if (has[4]) setRandomSwitch(val[4]);
  if (has[5]) setPeriod(val[5]);
  if (has[6]) setOffTimer(val[6]);
  if (has[7]) setOffMinutes(val[7]);
  if (has[8]) setMaxMa(val[8]);
  if (has[9]) setColorOrder(val[9]);
  webSendState();
}

static void handleNext() {
  if (!webAllowed()) return;
  settingsTouch();
  nextEffect();
  webSendState();
}

// эффект n из аргумента; false - ответ об ошибке уже отправлен
static bool webEffectArg(long& n) {
  if (webArgInt("n", 0, EFFECT_COUNT - 1, n) > 0) return true;
  webError(400, "n");
  return false;
}

static void handleEffectGet() {
  if (!webAuth()) return;
  long n;
  if (webEffectArg(n)) webSendEffect(n);
}

// POST /api/effect: n и любые из fav, scale, speed; show=1 - сделать этот эффект текущим (без временного показа).
// Для «Огня v2» (n = FIRE2_EFF) ещё shape, sparks, flicker (0-255) и цвет уровня жара: lv (0-5) вместе с любыми из r, g, b (0-255);
// и reset=1 - вернуть цвета уровней к значениям по умолчанию; у других эффектов эти поля - ошибка 400
static void handleEffectPost() {
  if (!webAllowed()) return;
  long n, fav, scale, speed, show, shape, sparks, flicker, lv, cr, cg, cb, rst;
  if (!webEffectArg(n)) return;
  int rf = webArgInt("fav", 0, 1, fav);
  int rs = webArgInt("scale", 0, 255, scale);
  int rp = webArgInt("speed", 0, 255, speed);
  int rw = webArgInt("show", 0, 1, show);
  int rh = webArgInt("shape", 0, 255, shape);
  int rk = webArgInt("sparks", 0, 255, sparks);
  int rl = webArgInt("flicker", 0, 255, flicker);
  int rv = webArgInt("lv", 0, FIRE2_LEVELS - 1, lv);
  int rr = webArgInt("r", 0, 255, cr);
  int rg = webArgInt("g", 0, 255, cg);
  int rb = webArgInt("b", 0, 255, cb);
  int rz = webArgInt("reset", 0, 1, rst);
  const int rc[] = {rf, rs, rp, rw, rh, rk, rl, rv, rr, rg, rb, rz};
  static const char* const names[] = {"fav", "scale", "speed", "show", "shape", "sparks", "flicker", "lv", "r", "g", "b", "reset"};
  for (byte i = 0; i < 12; i++) {
    if (rc[i] < 0) {
      webError(400, names[i]);
      return;
    }
  }
  MeteorCfg* meteor = webMeteorCfg(n);
  MeteorCfg next = meteor ? *meteor : MeteorCfg();
  long interval;
  int ri = webArgInt("interval", 1, METEOR_INTERVAL_MAX, interval);
  int ro = webArgColors(next);
  if (ri < 0 || (ri > 0 && !meteor)) {
    webError(400, "interval");
    return;
  }
  if (ro < 0 || (ro > 0 && !meteor)) {
    webError(400, "colors");
    return;
  }
  if (n != FIRE2_EFF) {   // поля «Огня v2» чужому эффекту не принадлежат
    for (byte i = 4; i < 12; i++) {
      if (rc[i] > 0) {
        webError(400, names[i]);
        return;
      }
    }
  } else if ((rr > 0 || rg > 0 || rb > 0) && rv <= 0) {   // цвет без номера уровня: непонятно, куда писать
    webError(400, "lv");
    return;
  }
  if (ri > 0) next.interval = interval;
  if (ri > 0 || ro > 0) {
    *meteor = next;
    EEmeteorCfg.update();
  }
  if (rf > 0) effAt(n).fav = fav;
  if (rs > 0) effAt(n).scale = scale;
  if (rp > 0) effAt(n).speed = speed;
  if (rh > 0) fire2.shape = shape;
  if (rk > 0) fire2.sparks = sparks;
  if (rl > 0) fire2.flicker = flicker;
  if (rv > 0) {
    if (rr > 0) fire2.col[lv][0] = cr;
    if (rg > 0) fire2.col[lv][1] = cg;
    if (rb > 0) fire2.col[lv][2] = cb;
  }
  bool doReset = rz > 0 && rst == 1;
  if (doReset) memcpy(fire2.col, Fire2().col, sizeof(fire2.col));   // цвета по умолчанию (фото костра)
  bool changed = doReset;
  for (byte i = 0; i < 11; i++) {
    if (i != 3 && i != 7 && rc[i] > 0) changed = true;   // show и lv сами по себе ничего не меняют
  }
  if (changed) effSave(n);
  if (rw > 0 && show) {
    forceTmr.stop();
    forceEff = n;   // и цель правок по UDP остаётся этим же эффектом
    curEff = n;
    if (cfg.autoCh) switchTmr.restart();   // отсчёт автосмены начинается заново
  }
  webSendEffect(n);
}

// ---------- сцены ----------
static void webSendScenes() {
  char b[640];   // худший случай (8 имён по 16 байт со схемами) - около 450; стек ESP8266 мал, лишнего не берём
  int n = snprintf(b, sizeof(b), "{\"max\":%d,\"scenes\":[", SCENE_SLOTS);
  bool first = true;
  for (int i = 0; i < SCENE_SLOTS && n < (int)sizeof(b) - 60; i++) {
    if (scenes[i].used != 1) continue;
    if (sceneMapN[i]) n += snprintf(b + n, sizeof(b) - n, "%s{\"i\":%d,\"name\":\"%s\",\"map\":%u}", first ? "" : ",", i, scenes[i].name, (unsigned)sceneMapN[i]);
    else n += snprintf(b + n, sizeof(b) - n, "%s{\"i\":%d,\"name\":\"%s\"}", first ? "" : ",", i, scenes[i].name);
    first = false;
  }
  snprintf(b + n, sizeof(b) - n, "]}");
  webJson(200, b);
}

static bool webSlotArg(long& slot) {
  if (webArgInt("slot", 0, SCENE_SLOTS - 1, slot) > 0) return true;
  webError(400, "slot");
  return false;
}

static void handleScenesGet() {
  if (!webAuth()) return;
  webSendScenes();
}

// POST /api/scenes/save: slot и name - сохранить текущие настройки; map=1 - ещё и схему светодиодов (число и координаты)
static void handleSceneSave() {
  if (!webAllowed()) return;
  long slot, withMap = 0;
  if (!webSlotArg(slot)) return;
  if (webArgInt("map", 0, 1, withMap) < 0) {
    webError(400, "map");
    return;
  }
  char name[SCENE_NAME_LEN + 1];
  if (!webServer.hasArg("name") || sceneCleanName(webServer.arg("name").c_str(), name) < 0) {
    webError(400, "name");
    return;
  }
  if (!sceneSave(slot, name, withMap == 1)) {
    webError(500, "fs");
    return;
  }
  webSendScenes();
}

// POST /api/scenes/load: slot - применить сцену, в ответе новое состояние
static void handleSceneLoad() {
  if (!webAllowed()) return;
  long slot;
  if (!webSlotArg(slot)) return;
  if (!sceneLoad(slot)) {
    webError(404, "empty");
    return;
  }
  webSendState();
}

static void handleSceneDelete() {
  if (!webAllowed()) return;
  long slot;
  if (!webSlotArg(slot)) return;
  if (scenes[slot].used != 1) {
    webError(404, "empty");
    return;
  }
  if (!sceneDelete(slot)) {
    webError(500, "fs");
    return;
  }
  webSendScenes();
}

// ---------- координаты светодиодов (редактор) ----------
static const char HEX_DIGITS[] = "0123456789abcdef";

static int hexVal(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

// GET /api/xy: {"n":число,"w":..,"h":..,"xy":"hex"} - по 4 символа на светодиод: x, y
static void handleXyGet() {
  if (!webAuth()) return;
  String body;
  body.reserve(60 + 4 * cfg.ledAm);
  char head[64];
  snprintf(head, sizeof(head), "{\"n\":%u,\"w\":%u,\"h\":%u,\"xy\":\"", (unsigned)cfg.ledAm, (unsigned)mm.w, (unsigned)mm.h);
  body += head;
  for (int i = 0; i < cfg.ledAm; i++) {
    for (int k = 0; k < 2; k++) {
      char two[3] = {HEX_DIGITS[xy[i][k] >> 4], HEX_DIGITS[xy[i][k] & 15], 0};
      body += two;
    }
  }
  body += "\"}";
  webJson(200, body.c_str());
}

// POST /api/xy?n=<число светодиодов>, тело - hex всех координат. n защищает от гонки: пока страница
// редактировала точки, число светодиодов могли изменить из приложения (409).
static void handleXyPost() {
  if (!webAllowed()) return;
  long n;
  if (webArgInt("n", 1, LED_MAX, n) <= 0) {
    webError(400, "n");
    return;
  }
  if (n != cfg.ledAm) {
    webError(409, "count");
    return;
  }
  const String& body = webServer.arg("plain");   // без копии: на 1000 светодиодов тело - 4 КБ
  if (!webServer.hasArg("plain") || (long)body.length() != 4 * n) {
    webError(400, "xy");
    return;
  }
  for (unsigned i = 0; i < body.length(); i++) {
    if (hexVal(body[i]) < 0) {
      webError(400, "xy");
      return;
    }
  }
  // всё проверено: применяем целиком
  for (long i = 0; i < n; i++) {
    for (int k = 0; k < 2; k++) xy[i][k] = hexVal(body[4 * i + 2 * k]) * 16 + hexVal(body[4 * i + 2 * k + 1]);
  }
  recalcBounds();
  coordsSave();
  char r[40];
  snprintf(r, sizeof(r), "{\"n\":%ld,\"w\":%u,\"h\":%u}", n, (unsigned)mm.w, (unsigned)mm.h);
  webJson(200, r);
}

// POST /api/led: i - зажечь светодиод номер i, off=1 - погасить и вернуть эффекты
static void handleLed() {
  if (!webAllowed()) return;
  long i, off;
  int ri = webArgInt("i", 0, cfg.ledAm - 1, i);
  int ro = webArgInt("off", 0, 1, off);
  // нужно ровно одно из двух: i или off=1
  if (ri < 0 || ro < 0 || (ri > 0 && ro > 0 && off) || (ri == 0 && !(ro > 0 && off))) {
    webError(400, ri < 0 ? "i" : ro < 0 ? "off" : (ri > 0 ? "off" : "i"));
    return;
  }
  if (ri > 0) ledHighlight(i);
  else ledHighlightOff();
  webJson(200, "{}");
}

// ---------- диагностика вывода на ленту (diag.ino) ----------
// GET /api/diag: текущий режим/период/оставшееся время выключения Wi-Fi.
static void handleDiagGet() {
  if (!webAuth()) return;
  uint32_t wifiLeft = diagWifiOffUntil ? (diagWifiOffUntil - millis()) / 1000 : 0;
  char b[80];
  snprintf(b, sizeof(b), "{\"mode\":%u,\"period\":%u,\"wifiOffLeft\":%lu}", diagMode, diagPeriodMs, (unsigned long)wifiLeft);
  webJson(200, b);
}

// POST /api/diag: mode (0 - выключить и вернуть эффекты, 1-7 - шаблон, см. diag.ino), period (мс, необязательно),
// wifioff (секунды выключения Wi-Fi, необязательно; устройство станет недоступным по сети до истечения срока).
static void handleDiagPost() {
  if (!webAllowed()) return;
  long mode, period, wifioff;
  int rm = webArgInt("mode", 0, DIAG_MODE_COUNT - 1, mode);
  int rp = webArgInt("period", 10, 2000, period);
  int rw = webArgInt("wifioff", 0, 120, wifioff);
  if (rm < 0 || rp < 0 || rw < 0) {
    webError(400, rm < 0 ? "mode" : rp < 0 ? "period" : "wifioff");
    return;
  }
  if (rp > 0) diagPeriodMs = period;
  if (rm > 0) {
    diagMode = mode;
    diagReset();
    if (diagMode == DIAG_OFF) strip->clearLedData();   // вернули эффекты - не оставлять кадр шаблона висеть, пока следующий не нарисован
  }
  webJson(200, "{}");
  if (rw > 0 && wifioff > 0) diagWifiOff(wifioff);   // ответ должен уйти раньше, чем погаснет Wi-Fi
}

// ---------- калибровка по видео ----------
static void webSendVcalib() {
  uint32_t e = vcRun ? millis() - vcT0 : 0;
  uint16_t n = vcRun ? vcCount : cfg.ledAm;
  int i = -1;
  if (vcRun && vcFrame >= 3) i = vcFrame - 3;
  char b[300];
  snprintf(b, sizeof(b),
           "{\"run\":%d,\"phase\":\"%s\",\"e\":%lu,\"i\":%d,\"n\":%u,\"delay\":%u,\"step\":%u,"
           "\"dark\":%d,\"flash\":%d,\"gap\":%d,\"end\":%d,\"marker\":%d,\"total\":%lu}",
           vcRun ? 1 : 0, vcRun ? vcPhaseName(e) : "idle", (unsigned long)e, i, (unsigned)n, (unsigned)vcDelay, (unsigned)vcStep,
           VC_DARK_MS, VC_FLASH_MS, VC_GAP_MS, VC_END_MS, VC_MARKER_LEDS,
           (unsigned long)(vcDelay * 1000UL + VC_DARK_MS + VC_FLASH_MS + VC_GAP_MS + (uint32_t)n * vcStep + VC_END_MS));
  webJson(200, b);
}

static void handleVcalibGet() {
  if (!webAuth()) return;
  webSendVcalib();
}

// POST /api/vcalib/start: delay 0-120 (с, по умолчанию 12), step 60-1000 (мс, по умолчанию 120)
static void handleVcalibStart() {
  if (!webAllowed()) return;
  long delaySec = VC_DELAY_DEFAULT, stepMs = VC_STEP_DEFAULT;
  if (webArgInt("delay", 0, 120, delaySec) < 0) {
    webError(400, "delay");
    return;
  }
  if (webArgInt("step", 60, 1000, stepMs) < 0) {
    webError(400, "step");
    return;
  }
  if (vcRun) {
    webError(409, "busy");
    return;
  }
  vcalibStart(delaySec, stepMs);
  webSendVcalib();
}

static void handleVcalibStop() {
  if (!webAllowed()) return;
  vcalibStop();
  webSendVcalib();
}

// ---------- обновление прошивки (ota.ino) ----------
static void handleOtaGet() {
  if (!webAuth()) return;
  char b[100];
  snprintf(b, sizeof(b), "{\"open\":%d,\"left\":%u,\"free\":%u,\"busy\":%d}", otaOpen() ? 1 : 0, (unsigned)otaLeftSec(),
           (unsigned)ESP.getFreeSketchSpace(), otaBusy ? 1 : 0);
  webJson(200, b);
}

static bool otaDenied = false, otaFailed = false;

static void otaFail(const char* why) {
  otaFailed = true;
  strncpy(otaDetail, why, sizeof(otaDetail) - 1);
  otaDetail[sizeof(otaDetail) - 1] = '\0';
}

// загрузка файла: вызывается по кускам. Файл принимается только при открытом окне и заголовке страницы
static void handleOtaUpload() {
  HTTPUpload& up = webServer.upload();
  if (up.status == UPLOAD_FILE_START) {
    otaDenied = otaFailed = false;
    otaDetail[0] = '\0';
    if (!otaOpen() || webServer.header(WEB_HDR) != WEB_HDR_VAL) {
      otaDenied = true;
      return;
    }
    otaBusy = true;
    uint32_t maxSpace = (ESP.getFreeSketchSpace() - 0x1000) & 0xFFFFF000;
    if (!Update.begin(maxSpace)) otaFail("begin");
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (otaDenied || otaFailed) return;
    if (Update.write(up.buf, up.currentSize) != up.currentSize) otaFail("write");
  } else if (up.status == UPLOAD_FILE_END) {
    if (otaDenied || otaFailed) return;
    if (!Update.end(true)) otaFail("end");
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    if (!otaDenied) Update.end();
    otaBusy = false;
  }
}

// ответ после загрузки: успех -> закрыть окно и перезагрузиться через 0,8 с (чтобы ответ дошёл до страницы)
static void handleOtaDone() {
  if (otaDenied || !otaOpen() || webServer.header(WEB_HDR) != WEB_HDR_VAL) {
    otaBusy = false;
    webError(403, "ota-closed");
    return;
  }
  if (otaFailed || Update.hasError()) {
    otaBusy = false;
    webError(500, "update");
    return;
  }
  otaCloseWindow();
  otaRebootAt = millis() + 800;
  if (otaRebootAt == 0) otaRebootAt = 1;
  webJson(200, "{\"ok\":1}");
}

// ---------- зоны (zones.ino) ----------
static void webSendZones() {
  String body;
  body.reserve(64 + (size_t)zonesCfg.count * 150);
  char head[48];
  snprintf(head, sizeof(head), "{\"mode\":%u,\"max\":%d,\"count\":%u,\"zones\":[", (unsigned)zonesCfg.mode, MAX_ZONES, (unsigned)zonesCfg.count);
  body += head;
  for (int i = 0; i < zonesCfg.count; i++) {
    const Zone& z = zonesCfg.zones[i];
    // перевірено найгірший випадок (15-байтне кирилічне ім'я, усі числові поля на максимумі) - рівно 226 Б
    // вмісту + '\0' = 227, тобто 230 залишало лише 3 Б запасу; піднято до 256, щоб не повторити баг з item[64]
    // у handlePlaylistPresetsGet (знайдений браузерними тестами - те саме обрізання, інший буфер).
    char item[256];
    snprintf(item, sizeof(item),
             "%s{\"i\":%d,\"name\":\"%s\",\"start\":%u,\"end\":%u,\"en\":%d,\"eff\":%u,\"bright\":%u,\"speed\":%u,"
             "\"scale\":%u,\"order\":%u,\"rev\":%d,\"useColor\":%d,\"r\":%u,\"g\":%u,\"b\":%u,"
             "\"plMode\":%u,\"plRef\":%u,\"plCount\":%u,\"plActive\":%u}",
             i ? "," : "", i, z.name, (unsigned)z.start, (unsigned)z.end, zoneEnabled(z) ? 1 : 0, (unsigned)z.effect,
             (unsigned)z.bright, (unsigned)z.speed, (unsigned)z.scale, (unsigned)z.order, zoneReverse(z) ? 1 : 0,
             zoneUseColor(z) ? 1 : 0, (unsigned)z.colR, (unsigned)z.colG, (unsigned)z.colB,
             (unsigned)z.pl.mode, (unsigned)z.pl.refZone, (unsigned)z.pl.count, (unsigned)zonePlaylistActiveEffect(i));
    body += item;
  }
  body += "]}";
  webJson(200, body.c_str());
}

static void handleZonesGet() {
  if (!webAuth()) return;
  webSendZones();
}

// POST /api/zones: i (необов'язково - індекс існуючої зони для редагування; без нього - створення нової).
// При створенні обов'язкові name, start, end; при редагуванні - будь-яке з полів. Все перевіряється, потім
// застосовується цілком ("все або нічого"); перетин з іншою зоною чи брак місця - 409.
static void handleZonesPost() {
  if (!webAllowed()) return;
  long i = -1;
  bool isEdit = false;
  if (webServer.hasArg("i")) {
    int r = webArgInt("i", 0, MAX_ZONES - 1, i);
    if (r <= 0 || i >= zonesCfg.count) {
      webError(r < 0 ? 400 : 404, "i");
      return;
    }
    isEdit = true;
  }
  Zone z = isEdit ? zonesCfg.zones[i] : Zone();
  bool any = false;
  bool hasName = webServer.hasArg("name");
  if (hasName) {
    char nm[ZONE_NAME_LEN + 1];
    if (zoneCleanName(webServer.arg("name").c_str(), nm) < 0) {
      webError(400, "name");
      return;
    }
    memcpy(z.name, nm, sizeof(nm));
    any = true;
  } else if (!isEdit) {
    webError(400, "name");
    return;
  }
  struct Item {
    const char* name;
    long lo, hi;
  };
  static const Item items[] = {
    {"start", 0, LED_MAX - 1}, {"end", 0, LED_MAX - 1}, {"en", 0, 1},  {"eff", 0, EFFECT_COUNT - 1}, {"bright", 0, 255},
    {"speed", 0, 255},         {"scale", 0, 255},        {"order", 0, ORDER_COUNT - 1}, {"rev", 0, 1}, {"useColor", 0, 1},
    {"r", 0, 255},             {"g", 0, 255},            {"b", 0, 255},
  };
  const int count = sizeof(items) / sizeof(items[0]);
  long val[sizeof(items) / sizeof(items[0])];
  bool has[sizeof(items) / sizeof(items[0])];
  for (int k = 0; k < count; k++) {
    int r = webArgInt(items[k].name, items[k].lo, items[k].hi, val[k]);
    if (r < 0) {
      webError(400, items[k].name);
      return;
    }
    has[k] = r > 0;
    any |= has[k];
  }
  if (!isEdit && !(has[0] && has[1])) {
    webError(400, !has[0] ? "start" : "end");
    return;
  }
  if (has[0]) z.start = val[0];
  if (has[1]) z.end = val[1];
  if (!zoneRangeValid(z.start, z.end)) {
    webError(400, "end");
    return;
  }
  if (has[2]) { if (val[2]) z.flags |= ZONE_FLAG_ENABLED; else z.flags &= ~ZONE_FLAG_ENABLED; }
  if (has[3]) z.effect = val[3];
  if (has[4]) z.bright = val[4];
  if (has[5]) z.speed = val[5];
  if (has[6]) z.scale = val[6];
  if (has[7]) z.order = val[7];
  if (has[8]) { if (val[8]) z.flags |= ZONE_FLAG_REVERSE; else z.flags &= ~ZONE_FLAG_REVERSE; }
  if (has[9]) { if (val[9]) z.flags |= ZONE_FLAG_USE_COLOR; else z.flags &= ~ZONE_FLAG_USE_COLOR; }
  if (has[10]) z.colR = val[10];
  if (has[11]) z.colG = val[11];
  if (has[12]) z.colB = val[12];
  if (!any) {
    webError(400, "name");
    return;
  }
  // зеркалити z.effect у slots[0] (SINGLE) лише якщо це поле справді правили цим запитом (нове - has[3]) або
  // зона щойно створюється (count==0 - немає чого зіпсувати); інакше правка довільного поля (напр. bright)
  // молча затирала б slots[0], заданий окремо через /api/zones/playlist/slot (баг).
  int idx = zoneWrite(isEdit ? (int)i : -1, z, !isEdit || has[3]);
  if (idx < 0) {
    webError(409, "range");
    return;
  }
  webSendZones();
}

static void handleZoneDelete() {
  if (!webAllowed()) return;
  long i;
  int r = webArgInt("i", 0, MAX_ZONES - 1, i);
  if (r <= 0 || i >= zonesCfg.count) {
    webError(r < 0 ? 400 : 404, "i");
    return;
  }
  zoneDelete(i);
  webSendZones();
}

static void handleZonesMode() {
  if (!webAllowed()) return;
  long m;
  if (webArgInt("mode", 0, 1, m) <= 0) {
    webError(400, "mode");
    return;
  }
  zonesSetMode(m);
  webSendZones();
}

// POST /api/zones/highlight: i - підсвітити межі зони i, off=1 - погасити й повернути ефекти (як /api/led)
static void handleZonesHighlight() {
  if (!webAllowed()) return;
  long i, off;
  int ri = webArgInt("i", 0, MAX_ZONES - 1, i);
  int ro = webArgInt("off", 0, 1, off);
  if (ri < 0 || ro < 0 || (ri > 0 && ro > 0 && off) || (ri == 0 && !(ro > 0 && off))) {
    webError(400, ri < 0 ? "i" : ro < 0 ? "off" : (ri > 0 ? "off" : "i"));
    return;
  }
  if (ri > 0) {
    if (i >= zonesCfg.count) {
      webError(404, "i");
      return;
    }
    zoneHighlight(i);
  } else {
    zoneHighlightOff();
  }
  webJson(200, "{}");
}

// POST /api/zones/preset: name=tree450 - застосувати "Ялинку 450" (Ялинка 1-400, Зірка 401-450); потребує ledAm == 450
static void handleZonesPreset() {
  if (!webAllowed()) return;
  if (webServer.arg("name") != "tree450") {
    webError(400, "name");
    return;
  }
  if (!zonesApplyTree450()) {
    webError(409, "ledAm");
    return;
  }
  webSendZones();
}

// ---------- playlist зони (Cycle 03) ----------
static void webSendPlaylist(int zi) {
  const Zone& z = zonesCfg.zones[zi];
  String body;
  body.reserve(64 + (size_t)PLAYLIST_MAX * 90);
  char head[80];
  snprintf(head, sizeof(head), "{\"i\":%d,\"mode\":%u,\"ref\":%u,\"max\":%d,\"count\":%u,\"active\":%u,\"slots\":[",
           zi, (unsigned)z.pl.mode, (unsigned)z.pl.refZone, PLAYLIST_MAX, (unsigned)z.pl.count, (unsigned)zonePlaylistActiveEffect(zi));
  body += head;
  for (byte k = 0; k < z.pl.count; k++) {
    const PlaylistSlot& s = z.pl.slots[k];
    char item[160];
    snprintf(item, sizeof(item),
             "%s{\"eff\":%u,\"dur\":%u,\"ovF\":%u,\"ovBright\":%u,\"ovSpeed\":%u,\"ovScale\":%u,\"ovR\":%u,\"ovG\":%u,\"ovB\":%u,\"ovDir\":%u}",
             k ? "," : "", (unsigned)s.effectId, (unsigned)s.durationS, (unsigned)s.ovFlags, (unsigned)s.ovBright,
             (unsigned)s.ovSpeed, (unsigned)s.ovScale, (unsigned)s.ovColR, (unsigned)s.ovColG, (unsigned)s.ovColB, (unsigned)s.ovDirection);
    body += item;
  }
  body += "]}";
  webJson(200, body.c_str());
}

static bool webZoneArg(long& i) {
  int r = webArgInt("i", 0, MAX_ZONES - 1, i);
  if (r <= 0 || i >= zonesCfg.count) {
    webError(r < 0 ? 400 : 404, "i");
    return false;
  }
  return true;
}

// GET /api/zones/playlist?i=N
static void handlePlaylistGet() {
  if (!webAuth()) return;
  long i;
  if (!webZoneArg(i)) return;
  webSendPlaylist(i);
}

// POST /api/zones/playlist/mode: i, mode (0..5 - PL_MODE_*), ref (0..MAX_ZONES-1, для INHERIT/SYNC)
static void handlePlaylistMode() {
  if (!webAllowed()) return;
  long i;
  if (!webZoneArg(i)) return;
  long mode, ref = zonesCfg.zones[i].pl.refZone;   // без явного "ref" лишаємо попередню ціль, а не скидаємо в 0
  int rm = webArgInt("mode", 0, PL_MODE_COUNT - 1, mode);
  int rr = webServer.hasArg("ref") ? webArgInt("ref", 0, MAX_ZONES - 1, ref) : 0;
  if (rm <= 0 || rr < 0) {
    webError(400, rm <= 0 ? "mode" : "ref");
    return;
  }
  if (!zonePlaylistSetMode(i, mode, ref)) {
    webError(400, "mode");
    return;
  }
  webSendPlaylist(i);
}

// POST /api/zones/playlist/slot: i, k (0..PLAYLIST_MAX-1), eff, dur, ovF, ovBright, ovSpeed, ovScale, ovR, ovG, ovB, ovDir.
// Редагує/додає один слот за індексом k (k == count - додає новий, збільшуючи count); eff і dur обов'язкові при додаванні.
static void handlePlaylistSlot() {
  if (!webAllowed()) return;
  long i;
  if (!webZoneArg(i)) return;
  long k;
  if (webArgInt("k", 0, PLAYLIST_MAX - 1, k) <= 0) {
    webError(400, "k");
    return;
  }
  Zone& z = zonesCfg.zones[i];
  bool isNew = (byte)k == z.pl.count;
  if ((byte)k > z.pl.count) {
    webError(400, "k");
    return;
  }
  PlaylistSlot s = isNew ? PlaylistSlot() : z.pl.slots[k];
  struct Item { const char* name; long lo, hi; };
  static const Item items[] = {
    {"eff", 0, EFFECT_COUNT - 1}, {"dur", 0, 255}, {"ovF", 0, 255}, {"ovBright", 0, 255}, {"ovSpeed", 0, 255},
    {"ovScale", 0, 255}, {"ovR", 0, 255}, {"ovG", 0, 255}, {"ovB", 0, 255}, {"ovDir", 0, 1},
  };
  const int count = sizeof(items) / sizeof(items[0]);
  long val[sizeof(items) / sizeof(items[0])];
  for (int n = 0; n < count; n++) {
    int r = webArgInt(items[n].name, items[n].lo, items[n].hi, val[n]);
    if (r < 0) { webError(400, items[n].name); return; }
    if (r == 0 && isNew && n < 2) { webError(400, items[n].name); return; }   // eff/dur обов'язкові при додаванні
    if (r > 0) {
      switch (n) {
        case 0: s.effectId = val[0]; break;
        case 1: s.durationS = val[1]; break;
        case 2: s.ovFlags = val[2]; break;
        case 3: s.ovBright = val[3]; break;
        case 4: s.ovSpeed = val[4]; break;
        case 5: s.ovScale = val[5]; break;
        case 6: s.ovColR = val[6]; break;
        case 7: s.ovColG = val[7]; break;
        case 8: s.ovColB = val[8]; break;
        case 9: s.ovDirection = val[9]; break;
      }
    }
  }
  z.pl.slots[k] = s;
  if (isNew) z.pl.count++;
  zoneRt[i].plIdx = 0;
  zoneRt[i].plStepStartMs = 0;
  zonesSave();
  webSendPlaylist(i);
}

// POST /api/zones/playlist/slot/delete: i, k - видаляє слот k, решта зсувається
static void handlePlaylistSlotDelete() {
  if (!webAllowed()) return;
  long i;
  if (!webZoneArg(i)) return;
  long k;
  if (webArgInt("k", 0, PLAYLIST_MAX - 1, k) <= 0) {
    webError(400, "k");
    return;
  }
  Zone& z = zonesCfg.zones[i];
  if ((byte)k >= z.pl.count) {
    webError(404, "k");
    return;
  }
  for (byte n = k; n + 1 < z.pl.count; n++) z.pl.slots[n] = z.pl.slots[n + 1];
  z.pl.count--;
  zoneRt[i].plIdx = 0;
  zoneRt[i].plStepStartMs = 0;
  zonesSave();
  webSendPlaylist(i);
}

// POST /api/zones/playlist/copy: from, to - копіює весь playlist однієї зони в іншу
static void handlePlaylistCopy() {
  if (!webAllowed()) return;
  long from, to;
  int rf = webArgInt("from", 0, MAX_ZONES - 1, from);
  int rt = webArgInt("to", 0, MAX_ZONES - 1, to);
  if (rf <= 0 || rt <= 0 || from >= zonesCfg.count || to >= zonesCfg.count) {
    webError(rf <= 0 ? 400 : rt <= 0 ? 400 : 404, rf <= 0 ? "from" : "to");
    return;
  }
  if (!zonePlaylistCopy(from, to)) {
    webError(400, "to");
    return;
  }
  webSendPlaylist(to);
}

// POST /api/zones/playlist/next: i - ручний перехід до наступного ефекту (SEQUENTIAL/RANDOM)
static void handlePlaylistNext() {
  if (!webAllowed()) return;
  long i;
  if (!webZoneArg(i)) return;
  if (!zonePlaylistNext(i)) {
    webError(400, "mode");
    return;
  }
  webSendPlaylist(i);
}

// GET /api/zones/playlist/presets - список демонстраційних наборів (назва, режим, довжина) для вебUI
static void handlePlaylistPresetsGet() {
  if (!webAuth()) return;
  String body = "{\"presets\":[";
  for (byte n = 0; n < DEMO_PRESET_COUNT; n++) {
    // 64 Б замалі: найдовша назва пресету ("Кольорові хвилі", кирилиця - 2 байти/символ) + обв'язка JSON дає
    // 66+ байт - snprintf обрізав рядок, видавав зламаний JSON без завершальних дужок (знайдено браузерними
    // тестами). 128 - з запасом на довші назви пресетів у майбутньому.
    char item[128];
    snprintf(item, sizeof(item), "%s{\"i\":%u,\"name\":\"%s\",\"mode\":%u,\"count\":%u}", n ? "," : "", n,
             DEMO_PRESETS[n].name, (unsigned)DEMO_PRESETS[n].mode, (unsigned)DEMO_PRESETS[n].count);
    body += item;
  }
  body += "]}";
  webJson(200, body.c_str());
}

// POST /api/zones/playlist/preset: i (зона), preset (0..DEMO_PRESET_COUNT-1) - застосувати набір (редагований після)
static void handlePlaylistPresetApply() {
  if (!webAllowed()) return;
  long i;
  if (!webZoneArg(i)) return;
  long preset;
  if (webArgInt("preset", 0, DEMO_PRESET_COUNT - 1, preset) <= 0) {
    webError(400, "preset");
    return;
  }
  if (!zonePlaylistApplyPreset(i, preset)) {
    webError(400, "preset");
    return;
  }
  webSendPlaylist(i);
}

// ========== Physical LED Segments & Color Calibration (Cycle 03в) ==========
// Формат і маршрути дзеркалять /api/zones* (design.md) - 0-based start/end, як і в /api/zones.

static void webSendSegments() {
  String body;
  body.reserve(64 + (size_t)segsCfg.count * 64);
  char head[48];
  snprintf(head, sizeof(head), "{\"count\":%u,\"max\":%d,\"segments\":[", (unsigned)segsCfg.count, MAX_SEGMENTS);
  body += head;
  for (byte i = 0; i < segsCfg.count; i++) {
    const PhysicalSegment& s = segsCfg.segments[i];
    char item[96];
    snprintf(item, sizeof(item), "%s{\"i\":%u,\"name\":\"%s\",\"start\":%u,\"end\":%u,\"order\":%u}", i ? "," : "", i,
             s.name, (unsigned)s.startLed, (unsigned)s.endLed, (unsigned)s.order);
    body += item;
  }
  body += "]}";
  webJson(200, body.c_str());
}

// GET /api/segments
static void handleSegmentsGet() {
  if (!webAuth()) return;
  webSendSegments();
}

// POST /api/segments: i (опційно - редагування), name, start, end, order
static void handleSegmentsPost() {
  if (!webAllowed()) return;
  long i = -1;
  bool isEdit = false;
  if (webServer.hasArg("i")) {
    int r = webArgInt("i", 0, MAX_SEGMENTS - 1, i);
    if (r <= 0 || i >= segsCfg.count) { webError(r < 0 ? 400 : 404, "i"); return; }
    isEdit = true;
  }
  PhysicalSegment s = isEdit ? segsCfg.segments[i] : PhysicalSegment();
  bool hasName = webServer.hasArg("name");
  if (hasName) {
    char nm[SEG_NAME_LEN + 1];
    if (zoneCleanName(webServer.arg("name").c_str(), nm) < 0) { webError(400, "name"); return; }
    memcpy(s.name, nm, sizeof(nm));
  } else if (!isEdit) {
    webError(400, "name");
    return;
  }
  long start, end, order;
  int rs = webArgInt("start", 0, LED_MAX - 1, start);
  int re = webArgInt("end", 0, LED_MAX - 1, end);
  int ro = webArgInt("order", 0, ORDER_COUNT - 1, order);
  if (rs < 0 || re < 0 || ro < 0) { webError(400, rs < 0 ? "start" : re < 0 ? "end" : "order"); return; }
  if (!isEdit && !(rs > 0 && re > 0)) { webError(400, rs == 0 ? "start" : "end"); return; }
  if (rs > 0) s.startLed = start;
  if (re > 0) s.endLed = end;
  if (ro > 0) s.order = order;
  int idx = segWrite(isEdit ? (int)i : -1, s);
  if (idx < 0) { webError(409, "range"); return; }   // перетин/вихід за межу/ліміт MAX_SEGMENTS - явна відмова, без обрізання
  webSendSegments();
}

// POST /api/segments/delete: i
static void handleSegmentsDelete() {
  if (!webAllowed()) return;
  long i;
  if (webArgInt("i", 0, MAX_SEGMENTS - 1, i) <= 0 || !segDelete(i)) { webError(404, "i"); return; }
  webSendSegments();
}

// GET /api/segments/check?ledAm=N - скільки ділянок вийде за нову межу (попередження ПЕРЕД зміною cfg.ledAm
// через /api/set, design.md "Перевірка при зміні кількості LED" - без автоматичного видалення/обрізання)
static void handleSegmentsCheck() {
  if (!webAuth()) return;
  long ledAm;
  if (webArgInt("ledAm", 1, LED_MAX, ledAm) <= 0) { webError(400, "ledAm"); return; }
  char body[32];
  snprintf(body, sizeof(body), "{\"beyond\":%d}", segsCountBeyond(ledAm));
  webJson(200, body);
}

// ---- безпечний тест кольорів (ledtest.ino) ----

static void webSendLedTest() {
  char body[160];
  snprintf(body, sizeof(body),
           "{\"mode\":%u,\"targetType\":%u,\"a\":%d,\"b\":%d,\"color\":%u,\"brightPct\":%u,\"stepMs\":%u,\"paused\":%d}",
           (unsigned)ledTestMode, (unsigned)ledTestTargetType, (int)ledTestA, (int)ledTestB, (unsigned)ledTestColor,
           (unsigned)ledTestBrightPct, (unsigned)ledTestStepMs, ledTestPaused ? 1 : 0);
  webJson(200, body);
}

static void handleLedTestGet() {
  if (!webAuth()) return;
  webSendLedTest();
}

// POST /api/ledtest/start: target(0 all/1 segment/2 led), a, b(опційно, лише для сегмента/діапазону), color(0..4)
static void handleLedTestStart() {
  if (!webAllowed()) return;
  long type, a, color;
  int rt = webArgInt("target", 0, LEDTEST_T_LED, type);
  int ra = webArgInt("a", 0, LED_MAX - 1, a);
  int rc = webArgInt("color", 0, LEDTEST_C_COUNT - 1, color);
  if (rt <= 0 || ra < 0 || rc <= 0) { webError(400, rt <= 0 ? "target" : ra < 0 ? "a" : "color"); return; }
  if (!ledTestStartManual(type, ra > 0 ? a : 0, 0, color)) { webError(400, "target"); return; }
  webSendLedTest();
}

static void handleLedTestColor() {
  if (!webAllowed()) return;
  long c;
  if (webArgInt("color", 0, LEDTEST_C_COUNT - 1, c) <= 0 || !ledTestSetColor(c)) { webError(400, "color"); return; }
  webSendLedTest();
}

static void handleLedTestNext() {
  if (!webAllowed()) return;
  ledTestNextColor();
  webSendLedTest();
}

static void handleLedTestPrev() {
  if (!webAllowed()) return;
  ledTestPrevColor();
  webSendLedTest();
}

// POST /api/ledtest/auto: step(мс, 100..60000)
static void handleLedTestAuto() {
  if (!webAllowed()) return;
  long step;
  if (webArgInt("step", 100, 60000, step) <= 0) { webError(400, "step"); return; }
  ledTestStartAuto(step);
  webSendLedTest();
}

// POST /api/ledtest/alt: segA, segB - почергове підсвічування двох сусідніх ділянок (пошук межі)
static void handleLedTestAlt() {
  if (!webAllowed()) return;
  long a, b;
  if (webArgInt("segA", 0, MAX_SEGMENTS - 1, a) <= 0 || webArgInt("segB", 0, MAX_SEGMENTS - 1, b) <= 0 || !ledTestStartAlt(a, b)) {
    webError(400, "segA");
    return;
  }
  webSendLedTest();
}

static void handleLedTestPause() {
  if (!webAllowed()) return;
  ledTestPause();
  webSendLedTest();
}

static void handleLedTestResume() {
  if (!webAllowed()) return;
  ledTestResume();
  webSendLedTest();
}

static void handleLedTestStop() {
  if (!webAllowed()) return;
  ledTestStop();
  webSendLedTest();
}

static void handleLedTestBright() {
  if (!webAllowed()) return;
  long pct;
  if (webArgInt("pct", 1, 100, pct) <= 0) { webError(400, "pct"); return; }
  ledTestSetBright(pct);
  webSendLedTest();
}

// POST /api/ledtest/boundary: action=first|last|whole|manual|next|prev, seg (first/last/whole), led (manual)
static void handleLedTestBoundary() {
  if (!webAllowed()) return;
  String action = webServer.arg("action");
  bool ok = false;
  if (action == "first" || action == "last" || action == "whole") {
    long seg;
    if (webArgInt("seg", 0, MAX_SEGMENTS - 1, seg) <= 0) { webError(400, "seg"); return; }
    ok = action == "first" ? ledTestFirstLed(seg) : action == "last" ? ledTestLastLed(seg) : ledTestWholeSegment(seg);
  } else if (action == "manual") {
    long led;
    if (webArgInt("led", 0, LED_MAX - 1, led) <= 0) { webError(400, "led"); return; }
    ok = ledTestManualLed(led);
  } else if (action == "next") {
    ok = ledTestMoveLed(1);
  } else if (action == "prev") {
    ok = ledTestMoveLed(-1);
  } else {
    webError(400, "action");
    return;
  }
  if (!ok) { webError(400, "action"); return; }
  webSendLedTest();
}

// ---- майстер калібрування RGB (rgbwizard.ino) ----

static void webSendWizard() {
  char body[160];
  snprintf(body, sizeof(body),
           "{\"step\":%u,\"channel\":%u,\"start\":%d,\"end\":%d,\"proposedOrder\":%u}",
           (unsigned)wiz.step, (unsigned)wiz.channel, (int)wiz.startLed, (int)wiz.endLed, (unsigned)wiz.proposedOrder);
  webJson(200, body);
}

static void handleWizardGet() {
  if (!webAuth()) return;
  webSendWizard();
}

// POST /api/wizard/start: start, end, name
static void handleWizardStart() {
  if (!webAllowed()) return;
  long start, end;
  if (webArgInt("start", 0, LED_MAX - 1, start) <= 0 || webArgInt("end", 0, LED_MAX - 1, end) <= 0) {
    webError(400, "start");
    return;
  }
  char nm[SEG_NAME_LEN + 1];
  if (zoneCleanName(webServer.arg("name").c_str(), nm) < 0) { webError(400, "name"); return; }
  if (!wizStart(start, end, nm)) { webError(400, "end"); return; }
  webSendWizard();
}

// POST /api/wizard/answer: ans (0 R, 1 G, 2 B, 3 не світиться, 4 кілька кольорів, 5 неоднорідна, 6 інше)
static void handleWizardAnswer() {
  if (!webAllowed()) return;
  long ans;
  if (webArgInt("ans", 0, WIZ_ANS_OTHER, ans) <= 0) { webError(400, "ans"); return; }
  bool ok = wizAnswer(ans);
  webSendWizard();
  (void)ok;   // статус і так видно у відповіді (step повернувся в IDLE при відмові) - окремого коду помилки нема
}

// POST /api/wizard/confirm: ok (1 - зберегти, 0 - відхилити контрольний тест)
static void handleWizardConfirm() {
  if (!webAllowed()) return;
  long ok;
  // webArgInt повертає 0 (не помилка), якщо "ok" взагалі відсутній у запиті - без обов'язковості (<= 0, не < 0)
  // змінна ok лишалась неініціалізованою і її сміттєве значення йшло у wizConfirm() (знайдено браузерними тестами).
  if (webArgInt("ok", 0, 1, ok) <= 0) { webError(400, "ok"); return; }
  bool saved = wizConfirm(ok != 0);
  char body[32];
  snprintf(body, sizeof(body), "{\"saved\":%d}", saved ? 1 : 0);
  webJson(200, body);
}

static void handleWizardCancel() {
  if (!webAllowed()) return;
  wizCancel();
  webSendWizard();
}

void webBegin() {
  scenesBegin();
  static const char* hdrs[] = {WEB_HDR, WEB_TOKEN};
  // (size_t): на ядре 3.x без приведения выбирается шаблон collectHeaders(const Args&...) и сборка падает
  webServer.collectHeaders(hdrs, (size_t)2);
  webServer.on("/", HTTP_GET, handleRoot);
  webServer.on("/api/state", HTTP_GET, handleState);
  webServer.on("/api/set", HTTP_POST, handleSet);
  webServer.on("/api/next", HTTP_POST, handleNext);
  webServer.on("/api/effect", HTTP_GET, handleEffectGet);
  webServer.on("/api/effect", HTTP_POST, handleEffectPost);
  webServer.on("/api/schedule", HTTP_GET, handleScheduleGet);
  webServer.on("/api/schedule", HTTP_POST, handleSchedulePost);
  webServer.on("/api/time", HTTP_POST, handleTimePost);
  webServer.on("/api/auth", HTTP_GET, handleAuthGet);
  webServer.on("/api/auth", HTTP_POST, handleAuthPost);
  webServer.on("/api/ota", HTTP_GET, handleOtaGet);
  webServer.on("/update", HTTP_POST, handleOtaDone, handleOtaUpload);
  webServer.on("/api/vcalib", HTTP_GET, handleVcalibGet);
  webServer.on("/api/vcalib/start", HTTP_POST, handleVcalibStart);
  webServer.on("/api/vcalib/stop", HTTP_POST, handleVcalibStop);
  webServer.on("/api/xy", HTTP_GET, handleXyGet);
  webServer.on("/api/xy", HTTP_POST, handleXyPost);
  webServer.on("/api/led", HTTP_POST, handleLed);
  webServer.on("/api/diag", HTTP_GET, handleDiagGet);
  webServer.on("/api/diag", HTTP_POST, handleDiagPost);
  webServer.on("/api/scenes", HTTP_GET, handleScenesGet);
  webServer.on("/api/scenes/save", HTTP_POST, handleSceneSave);
  webServer.on("/api/scenes/load", HTTP_POST, handleSceneLoad);
  webServer.on("/api/scenes/delete", HTTP_POST, handleSceneDelete);
  webServer.on("/api/zones", HTTP_GET, handleZonesGet);
  webServer.on("/api/zones", HTTP_POST, handleZonesPost);
  webServer.on("/api/zones/delete", HTTP_POST, handleZoneDelete);
  webServer.on("/api/zones/mode", HTTP_POST, handleZonesMode);
  webServer.on("/api/zones/highlight", HTTP_POST, handleZonesHighlight);
  webServer.on("/api/zones/preset", HTTP_POST, handleZonesPreset);
  webServer.on("/api/zones/playlist", HTTP_GET, handlePlaylistGet);
  webServer.on("/api/zones/playlist/mode", HTTP_POST, handlePlaylistMode);
  webServer.on("/api/zones/playlist/slot", HTTP_POST, handlePlaylistSlot);
  webServer.on("/api/zones/playlist/slot/delete", HTTP_POST, handlePlaylistSlotDelete);
  webServer.on("/api/zones/playlist/copy", HTTP_POST, handlePlaylistCopy);
  webServer.on("/api/zones/playlist/next", HTTP_POST, handlePlaylistNext);
  webServer.on("/api/zones/playlist/presets", HTTP_GET, handlePlaylistPresetsGet);
  webServer.on("/api/zones/playlist/preset", HTTP_POST, handlePlaylistPresetApply);
  webServer.on("/api/segments", HTTP_GET, handleSegmentsGet);
  webServer.on("/api/segments", HTTP_POST, handleSegmentsPost);
  webServer.on("/api/segments/delete", HTTP_POST, handleSegmentsDelete);
  webServer.on("/api/segments/check", HTTP_GET, handleSegmentsCheck);
  webServer.on("/api/ledtest", HTTP_GET, handleLedTestGet);
  webServer.on("/api/ledtest/start", HTTP_POST, handleLedTestStart);
  webServer.on("/api/ledtest/color", HTTP_POST, handleLedTestColor);
  webServer.on("/api/ledtest/next", HTTP_POST, handleLedTestNext);
  webServer.on("/api/ledtest/prev", HTTP_POST, handleLedTestPrev);
  webServer.on("/api/ledtest/auto", HTTP_POST, handleLedTestAuto);
  webServer.on("/api/ledtest/alt", HTTP_POST, handleLedTestAlt);
  webServer.on("/api/ledtest/pause", HTTP_POST, handleLedTestPause);
  webServer.on("/api/ledtest/resume", HTTP_POST, handleLedTestResume);
  webServer.on("/api/ledtest/stop", HTTP_POST, handleLedTestStop);
  webServer.on("/api/ledtest/bright", HTTP_POST, handleLedTestBright);
  webServer.on("/api/ledtest/boundary", HTTP_POST, handleLedTestBoundary);
  webServer.on("/api/wizard", HTTP_GET, handleWizardGet);
  webServer.on("/api/wizard/start", HTTP_POST, handleWizardStart);
  webServer.on("/api/wizard/answer", HTTP_POST, handleWizardAnswer);
  webServer.on("/api/wizard/confirm", HTTP_POST, handleWizardConfirm);
  webServer.on("/api/wizard/cancel", HTTP_POST, handleWizardCancel);
  webServer.onNotFound([]() { webError(404, "not found"); });
  webServer.begin();
  if (MDNS.begin(MDNS_NAME)) MDNS.addService("http", "tcp", 80);
}

void webTick() {
  otaTick();
  if (hlTmr.ready()) {
    if (zoneHlIdx >= 0) zoneHighlightOff();
    else ledHighlightOff();
  }
  webServer.handleClient();
  GT_MDNS_UPDATE();
}
