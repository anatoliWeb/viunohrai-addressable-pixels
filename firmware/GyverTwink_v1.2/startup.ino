void portalRoutine() {
  // запускаем portal
  portalStart();
  DEBUGLN("Portal start");

  // ждём действий пользователя, мигаем
  while (!portalTick()) fader(CRGB::Blue);

  // если это 1 connect, 2 ap, 3 local, обновляем данные в епр
  if (portalStatus() <= 3) EEwifi.updateNow();

  DEBUG("Portal status: ");
  DEBUGLN(portalStatus());
}

void startStrip() {
  strip = &FastLED.addLeds<LED_TYPE, LED_PIN, LED_ORDER>(leds, LED_MAX).setCorrection(TypicalLEDStrip);
  // showLeds() не вимикає дизеринг сам (на відміну від FastLED.show), а при <100 кадрів/с він видимо блимає
  strip->setDither(DISABLE_DITHER);
  colorOrderApply();   // порядок по умолчанию; настоящий читается из EEPROM позже
  strip->setLeds(leds, LED_MAX);
  strip->clearLedData();
  // выводим ргб
  leds[0] = CRGB::Red;
  leds[1] = CRGB::Green;
  leds[2] = CRGB::Blue;
  ledsShow(50);
}

bool checkButton() {
  uint32_t tmr = millis();
  while (millis() - tmr < 2000) {
    btn.tick();
    if (btn.state()) return true;
  }
  return false;
}

// customPass - взять пароль точки из portalCfg.pass (иначе GT_AP_PASS).
// После неудачного подключения к роутеру в pass лежит пароль роутера, его использовать нельзя.
void setupAP(bool customPass) {
  DEBUG("AP Mode");
  WiFi.disconnect();
  WiFi.mode(WIFI_AP);
  WiFi.softAP(GT_AP_SSID, (customPass && strlen(portalCfg.pass) >= 8) ? portalCfg.pass : GT_AP_PASS);
  myIP = WiFi.softAPIP();
  fadeBlink(CRGB::Magenta);
}

void setupSTA() {
  DEBUG("Connecting to AP... ");
  WiFi.softAPdisconnect();
  WiFi.disconnect();
  WiFi.mode(WIFI_STA);
  WiFi.begin(portalCfg.SSID, portalCfg.pass);
  uint32_t tmr = millis();
  bool state = false;
  while (millis() - tmr < 15000) {
    if (WiFi.status() == WL_CONNECTED) {
      fadeBlink(CRGB::Green);
      DEBUGLN("ok");
      myIP = WiFi.localIP();
      // WiFi.setSleep(false) пробовали как обход мигания (раунд 4, 2026-12-20) - отменено: лента стала
      // полностью гаснуть через несколько минут работы (тот же симптом, что раньше давал
      // FASTLED_RMT_BUILTIN_DRIVER - см. platform_config.h). Отключённый power save держит радио активнее
      // обычного, что, похоже, усиливает конфликт прерываний с RMT вместо того, чтобы его уменьшить.
      // Мигание без полного отключения ленты - меньшее зло. См. docs/DECISIONS.md.
      return;
    }
    fader(CRGB::Yellow);
    yield();
  }
  fadeBlink(CRGB::Red);
  DEBUGLN("fail");
  setupAP(false);
}
