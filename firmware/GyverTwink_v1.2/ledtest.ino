// Безпечний тест кольорів фізичних ділянок (Cycle 03в): варіант уже наявного ledHighlight/diag.ino - подавляє
// звичайний рендер на час тесту, кадр формується в рендер-циклі (Timer.h, неблокуюче), той самий єдиний
// вихід на ленту (ledsShow). Не новий паралельний шлях виводу. Керування - GET/POST /api/ledtest* (web.ino).

#define LEDTEST_OFF 0
#define LEDTEST_MANUAL 1   // ручний колір на обраній цілі, лишається активним до наступної команди
#define LEDTEST_AUTO 2     // автоматична послідовність кольорів по таймеру (крок/пауза/продовження/повтор/стоп)
#define LEDTEST_ALT 3      // почергове підсвічування двох сусідніх ділянок (пошук межі)

#define LEDTEST_T_ALL 0
#define LEDTEST_T_SEGMENT 1
#define LEDTEST_T_LED 2
#define LEDTEST_T_RANGE 3   // довільний [a,b) напряму (використовує майстер калібрування, rgbwizard.ino)

#define LEDTEST_C_RED 0
#define LEDTEST_C_GREEN 1
#define LEDTEST_C_BLUE 2
#define LEDTEST_C_WHITE 3
#define LEDTEST_C_OFF 4
#define LEDTEST_C_COUNT 5

#define LEDTEST_TIMEOUT_MS 120000UL   // відсутність команд клієнта стільки - автоматичне відновлення нормальної роботи

// ledTestMode/ledTestTargetType/ledTestA/ledTestB/ledTestColor/ledTestBrightPct/ledTestStepMs/ledTestPaused/
// ledTestLastCmdMs оголошені в головному файлі (як diagMode) - потрібні в loop(), а вкладки склеюються після нього.

static void ledTestTouch() {
  ledTestLastCmdMs = millis();
}

static CRGB ledTestColorCRGB(byte c) {
  switch (c) {
    case LEDTEST_C_RED: return CRGB::Red;
    case LEDTEST_C_GREEN: return CRGB::Green;
    case LEDTEST_C_BLUE: return CRGB::Blue;
    case LEDTEST_C_WHITE: return CRGB::White;
    default: return CRGB::Black;
  }
}

// діапазон [a,b) активної цілі; порожній діапазон (a==b) - ціль недійсна (наприклад сегмент видалено під час тесту)
static void ledTestRangeOf(byte type, int16_t ta, int16_t tb, int& a, int& b) {
  a = b = 0;
  if (type == LEDTEST_T_ALL) {
    a = 0;
    b = cfg.ledAm;
  } else if (type == LEDTEST_T_SEGMENT) {
    if (ta < 0 || ta >= segsCfg.count) return;
    const PhysicalSegment& s = segsCfg.segments[ta];
    a = s.startLed;
    b = min((int)s.endLed + 1, (int)cfg.ledAm);
  } else if (type == LEDTEST_T_LED) {
    if (ta < 0 || ta >= cfg.ledAm) return;
    a = ta;
    b = ta + 1;
  } else {   // LEDTEST_T_RANGE
    a = constrain((int)ta, 0, (int)cfg.ledAm);
    b = constrain((int)tb, a, (int)cfg.ledAm);
  }
}

byte ledTestBri() {
  return (uint16_t)limitedBright(255) * ledTestBrightPct / 100;
}

void ledTestStop() {
  ledTestMode = LEDTEST_OFF;
  strip->clearLedData();
  ledsShow(0);
}

void ledTestCheckTimeout() {
  if (ledTestMode && !ledTestPaused && millis() - ledTestLastCmdMs > LEDTEST_TIMEOUT_MS) ledTestStop();
}

bool ledTestSetTarget(byte type, int16_t a, int16_t b) {
  if (type > LEDTEST_T_RANGE) return false;
  // ціль мусить реально існувати ЗАРАЗ - інакше /api/ledtest/start мовчки "успішно" вмикав тест на неіснуючій
  // ділянці/LED (пуста ціль визначалась лише пізніше, в ledTestRangeOf під час рендеру) - знайдено браузерними
  // тестами. LEDTEST_T_ALL/LEDTEST_T_RANGE перевіряти нічим (ALL завжди валідна, RANGE обмежує caller - wizard).
  if (type == LEDTEST_T_SEGMENT && (a < 0 || a >= segsCfg.count)) return false;
  if (type == LEDTEST_T_LED && (a < 0 || a >= cfg.ledAm)) return false;
  ledTestTargetType = type;
  ledTestA = a;
  ledTestB = b;
  ledTestTouch();
  return true;
}

bool ledTestSetColor(byte c) {
  if (c >= LEDTEST_C_COUNT) return false;
  ledTestColor = c;
  ledTestTouch();
  return true;
}

void ledTestNextColor() { ledTestSetColor((ledTestColor + 1) % LEDTEST_C_COUNT); }
void ledTestPrevColor() { ledTestSetColor((ledTestColor + LEDTEST_C_COUNT - 1) % LEDTEST_C_COUNT); }

bool ledTestStartManual(byte type, int16_t a, int16_t b, byte color) {
  if (!ledTestSetTarget(type, a, b)) return false;
  if (!ledTestSetColor(color)) return false;
  ledTestMode = LEDTEST_MANUAL;
  ledTestPaused = false;
  return true;
}

bool ledTestStartAuto(uint16_t stepMs) {
  ledTestStepMs = constrain(stepMs, 100, 60000);
  ledTestMode = LEDTEST_AUTO;
  ledTestPaused = false;
  ledTestColor = LEDTEST_C_RED;
  ledTestTouch();
  return true;
}

bool ledTestStartAlt(int16_t segA, int16_t segB) {
  if (segA < 0 || segA >= segsCfg.count || segB < 0 || segB >= segsCfg.count || segA == segB) return false;
  ledTestA = segA;
  ledTestB = segB;
  ledTestMode = LEDTEST_ALT;
  ledTestPaused = false;
  ledTestColor = LEDTEST_C_WHITE;
  ledTestTouch();
  return true;
}

bool ledTestPause() {
  if (!ledTestMode) return false;
  ledTestPaused = true;
  ledTestTouch();
  return true;
}

bool ledTestResume() {
  if (!ledTestMode) return false;
  ledTestPaused = false;
  ledTestTouch();
  return true;
}

void ledTestSetBright(byte pct) {
  ledTestBrightPct = constrain(pct, 1, 100);
  ledTestTouch();
}

// ---- пошук меж ділянок (design.md "Режим меж ділянок") ----
bool ledTestFirstLed(int16_t segIdx) {
  if (segIdx < 0 || segIdx >= segsCfg.count) return false;
  return ledTestStartManual(LEDTEST_T_LED, segsCfg.segments[segIdx].startLed, 0, LEDTEST_C_WHITE);
}

bool ledTestLastLed(int16_t segIdx) {
  if (segIdx < 0 || segIdx >= segsCfg.count) return false;
  return ledTestStartManual(LEDTEST_T_LED, segsCfg.segments[segIdx].endLed, 0, LEDTEST_C_WHITE);
}

bool ledTestWholeSegment(int16_t segIdx) {
  if (segIdx < 0 || segIdx >= segsCfg.count) return false;
  return ledTestStartManual(LEDTEST_T_SEGMENT, segIdx, 0, LEDTEST_C_WHITE);
}

bool ledTestManualLed(int16_t n) {
  if (n < 0 || n >= cfg.ledAm) return false;
  return ledTestStartManual(LEDTEST_T_LED, n, 0, LEDTEST_C_WHITE);
}

bool ledTestMoveLed(int delta) {
  if (ledTestTargetType != LEDTEST_T_LED) return false;
  int16_t n = constrain((int)ledTestA + delta, 0, (int)cfg.ledAm - 1);
  return ledTestSetTarget(LEDTEST_T_LED, n, 0);
}

void ledTestRender() {
  static Timer tmr(30);
  tmr.setPrd(ledTestStepMs);
  for (int i = 0; i < cfg.ledAm; i++) leds[i] = CRGB();

  if (ledTestMode == LEDTEST_ALT) {
    static bool flip = false;   // стан зберігається між кадрами - перемикається лише раз на крок таймера
    if (!ledTestPaused && tmr.ready()) flip = !flip;
    int a, b;
    ledTestRangeOf(LEDTEST_T_SEGMENT, flip ? ledTestA : ledTestB, 0, a, b);
    for (int i = a; i < b; i++) leds[i] = CRGB::White;
    ledsShow(ledTestBri());
    return;
  }

  if (ledTestMode == LEDTEST_AUTO && !ledTestPaused && tmr.ready()) ledTestNextColor();

  int a, b;
  ledTestRangeOf(ledTestTargetType, ledTestA, ledTestB, a, b);
  CRGB c = ledTestColorCRGB(ledTestColor);
  for (int i = a; i < b; i++) leds[i] = c;
  ledsShow(ledTestBri());
}
