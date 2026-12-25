// Тесты диагностического режима (diag.ino, см. openspec/changes/fix-led-output-flicker/).
// Подключается в конец test_firmware.cpp.

static int countColor(CRGB c) {
  int n = 0;
  for (int i = 0; i < cfg.ledAm; i++) n += (leds[i] == c);
  return n;
}

static void runDiagFrame() {
  fakeMillis() += 40;
  diagRender();
}

TEST(diag_solid_colors_fill_the_whole_strip) {
  resetAll();
  cfg.ledAm = 50;
  diagMode = DIAG_RED;
  runDiagFrame();
  CHECK_EQ(countColor(CRGB::Red), 50);
  diagMode = DIAG_GREEN;
  diagReset();
  runDiagFrame();
  CHECK_EQ(countColor(CRGB::Green), 50);
  diagMode = DIAG_BLUE;
  diagReset();
  runDiagFrame();
  CHECK_EQ(countColor(CRGB::Blue), 50);
  diagMode = DIAG_WHITE;
  diagReset();
  runDiagFrame();
  CHECK_EQ(countColor(CRGB::White), 50);
}

TEST(diag_alt_red_white_switches_colour_every_period) {
  resetAll();
  cfg.ledAm = 20;
  diagMode = DIAG_ALT_RED_WHITE;
  diagPeriodMs = 30;
  runDiagFrame();
  bool firstRed = countColor(CRGB::Red) == 20;
  bool firstWhite = countColor(CRGB::White) == 20;
  CHECK(firstRed || firstWhite);
  runDiagFrame();
  // второй кадр - обязательно другой цвет, не тот же самый (иначе это не чередование)
  if (firstRed) CHECK_EQ(countColor(CRGB::White), 20);
  else CHECK_EQ(countColor(CRGB::Red), 20);
}

TEST(diag_one_frame_shows_only_once_even_across_many_calls) {
  resetAll();
  cfg.ledAm = 10;
  diagMode = DIAG_ONE_FRAME;
  diagReset();
  size_t before = stripObj.shown.size();
  for (int f = 0; f < 20; f++) runDiagFrame();
  CHECK_EQ(stripObj.shown.size(), before + 1);   // show() вызван ровно один раз, не 20
  CHECK_EQ(countColor(CRGB::White), 10);
}

TEST(diag_repeat_same_keeps_sending_the_unchanged_buffer) {
  resetAll();
  cfg.ledAm = 10;
  diagMode = DIAG_REPEAT_SAME;
  for (int i = 0; i < 10; i++) leds[i] = CRGB(11, 22, 33);   // кадр, который "уже есть" до включения режима
  size_t before = stripObj.shown.size();
  for (int f = 0; f < 5; f++) runDiagFrame();
  CHECK_EQ(stripObj.shown.size(), before + 5);   // show() вызывается каждый раз
  for (int i = 0; i < 10; i++) CHECK(leds[i] == CRGB(11, 22, 33));   // буфер никто не менял
}

TEST(diag_mode_off_lets_effects_render_again) {
  resetAll();
  cfg.ledAm = 10;
  diagMode = DIAG_RED;
  runDiagFrame();
  CHECK_EQ(countColor(CRGB::Red), 10);
  diagMode = DIAG_OFF;
  fakeMillis() += 40;
  effects();   // штатный путь (см. loop() в прошивке): diagMode == 0 -> effects(), не diagRender()
  CHECK(countColor(CRGB::Red) != 10);   // эффект уже нарисовал что-то своё поверх
}

TEST(diag_wifi_off_disables_radio_and_comes_back_on_its_own) {
  resetAll();
  diagWifiOff(5);
  CHECK_EQ(WiFi.mode_, WIFI_OFF);
  fakeMillis() += 4000;
  diagWifiCheck();
  CHECK_EQ(WiFi.mode_, WIFI_OFF);   // ещё не прошло 5 секунд
  fakeMillis() += 2000;
  diagWifiCheck();
  CHECK_EQ(WiFi.mode_, WIFI_STA);   // 5 секунд прошло - вернулось само
}

// ---------- API ----------
TEST(api_diag_sets_mode_and_period) {
  resetAll();
  Resp r = webPost("/api/diag", {{"mode", "1"}, {"period", "50"}});
  CHECK_EQ(r.code, 200);
  CHECK_EQ(diagMode, DIAG_RED);
  CHECK_EQ(diagPeriodMs, 50);
  Resp g = webGet("/api/diag");
  CHECK_EQ(jnum(g, "mode"), DIAG_RED);
  CHECK_EQ(jnum(g, "period"), 50);
}

TEST(api_diag_mode_off_clears_the_led_buffer) {
  resetAll();
  cfg.ledAm = 5;
  for (int i = 0; i < 5; i++) leds[i] = CRGB::Red;
  webPost("/api/diag", {{"mode", "0"}});
  for (int i = 0; i < 5; i++) CHECK(leds[i] == CRGB());
}

TEST(api_diag_rejects_out_of_range_values) {
  resetAll();
  Resp r1 = webPost("/api/diag", {{"mode", "99"}});
  CHECK_EQ(r1.code, 400);
  Resp r2 = webPost("/api/diag", {{"wifioff", "999"}});
  CHECK_EQ(r2.code, 400);
}

TEST(api_diag_needs_the_page_header_like_other_routes) {
  resetAll();
  webReady();
  Resp r = webServer.test(HTTP_POST, "/api/diag", {{"mode", "1"}}, {});
  CHECK_EQ(r.code, 403);
  CHECK_EQ(diagMode, DIAG_OFF);
}
