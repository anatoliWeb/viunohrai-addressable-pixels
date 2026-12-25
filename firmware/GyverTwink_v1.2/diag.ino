// Диагностический режим (аудит спалахов, см. openspec/changes/fix-led-output-flicker/): подменяет
// рендер эффектов известными шаблонами, чтобы проверить сам вывод на ленту (FastLED.show/RMT/питание)
// в отрыве от логики эффектов. Пока активен (diagMode != DIAG_OFF), effects() не вызывается (см. loop()
// в главном скетче) - шаблон не смешивается с текущим эффектом/зонами. Управление: GET/POST /api/diag.

#define DIAG_OFF 0
#define DIAG_RED 1
#define DIAG_GREEN 2
#define DIAG_BLUE 3
#define DIAG_WHITE 4
#define DIAG_ALT_RED_WHITE 5   // чередование раз в diagPeriodMs - проверка "спалах другим кольором" на предсказуемом шаблоне
#define DIAG_ONE_FRAME 6       // один кадр отправляется один раз и больше не повторяется (ledsShow не вызывается снова)
#define DIAG_REPEAT_SAME 7     // тот же кадр отправляется заново каждый diagPeriodMs (буфер между вызовами не меняется)
#define DIAG_MODE_COUNT 8

// diagMode/diagPeriodMs/diagOneFrameDone/diagWifiOffUntil объявлены в главном файле (как calibF/otaBusy) -
// нужны в loop(), а вкладки склеиваются после него.

static void diagFill(CRGB c) {
  for (int i = 0; i < cfg.ledAm; i++) leds[i] = c;
}

// сброс состояния режима при включении/смене (одного кадра, чередования) - вызывать при записи diagMode
void diagReset() {
  diagOneFrameDone = false;
}

void diagRender() {
  static Timer diagTmr(30);
  diagTmr.setPrd(diagPeriodMs);

  if (diagMode == DIAG_ONE_FRAME) {
    if (diagOneFrameDone) return;   // кадр уже отправлен один раз - больше ledsShow не дёргаем вовсе
    diagFill(CRGB::White);
    ledsShow(limitedBright(cfg.bright));
    diagOneFrameDone = true;
    return;
  }

  if (!diagTmr.ready()) return;
  switch (diagMode) {
    case DIAG_RED: diagFill(CRGB::Red); break;
    case DIAG_GREEN: diagFill(CRGB::Green); break;
    case DIAG_BLUE: diagFill(CRGB::Blue); break;
    case DIAG_WHITE: diagFill(CRGB::White); break;
    case DIAG_ALT_RED_WHITE: {
      static bool flip = false;
      diagFill(flip ? CRGB::White : CRGB::Red);
      flip = !flip;
      break;
    }
    case DIAG_REPEAT_SAME: break;   // буфер не трогаем вовсе - на ленту снова и снова уходит тот же кадр
    default: return;
  }
  ledsShow(limitedBright(cfg.bright));
}

// выключить Wi-Fi на N секунд (0 - не трогать): сравнить мерцание ленты при активном и выключенном радио.
// Пока радио выключено, устройство недоступно по сети - вернуть команду оттуда нечем, поэтому радио
// включается обратно само по таймеру (diagWifiCheck, вызывается из loop() всегда, независимо от diagMode).
void diagWifiOff(uint16_t seconds) {
  if (seconds == 0) return;
  diagWifiOffUntil = millis() + (uint32_t)seconds * 1000ul;
  WiFi.mode(WIFI_OFF);
}

void diagWifiCheck() {
  if (diagWifiOffUntil && (int32_t)(millis() - diagWifiOffUntil) >= 0) {
    diagWifiOffUntil = 0;
    WiFi.mode(WIFI_STA);
    WiFi.begin();   // без аргументов - ESP8266/ESP32 переподключаются по сохранённым в NVS/флеше данным сети
  }
}
