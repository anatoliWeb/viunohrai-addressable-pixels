// Тести Cycle 03в: PhysicalSegment[] (segments.ino, colorder.ino), безпечний тест кольорів (ledtest.ino),
// майстер калібрування RGB (rgbwizard.ino), API (web.ino), міграція Zone.order -> PhysicalSegment.
// Подключается в конец test_firmware.cpp, после test_zones_cases.h (makeZone) и test_web_cases.h (webPost/webGet).

static void setupStrip(int n) {
  cfg.ledAm = n;
  stripObj.setLeds(leds, LED_MAX);
  for (int i = 0; i < n; i++) leds[i] = CRGB(10, 20, 30);
}

// ================= CRUD і валідація =================
TEST(seg_create_rejects_overlap_and_out_of_range) {
  resetAll();
  PhysicalSegment a;
  a.startLed = 0;
  a.endLed = 99;
  CHECK(segWrite(-1, a) == 0);
  PhysicalSegment b;
  b.startLed = 50;
  b.endLed = 150;   // перетин з a
  CHECK(segWrite(-1, b) < 0);
  CHECK_EQ(segsCfg.count, (byte)1);   // відмова - нічого не змінилось
  PhysicalSegment c;
  c.startLed = 0;
  c.endLed = LED_MAX;   // виходить за межу (endLed має бути < LED_MAX)
  CHECK(segWrite(-1, c) < 0);
  PhysicalSegment d;
  d.startLed = 10;
  d.endLed = 5;   // start > end
  CHECK(segWrite(-1, d) < 0);
}

TEST(seg_edit_does_not_conflict_with_itself_but_checks_others) {
  resetAll();
  PhysicalSegment a;
  a.startLed = 0;
  a.endLed = 9;
  CHECK(segWrite(-1, a) == 0);
  PhysicalSegment b;
  b.startLed = 10;
  b.endLed = 19;
  CHECK(segWrite(-1, b) == 1);
  PhysicalSegment a2;
  a2.startLed = 0;
  a2.endLed = 10;   // перетинає себе (дозволено) і b (заборонено)
  CHECK(segWrite(0, a2) < 0);
  a2.endLed = 5;   // не перетинає нічого
  CHECK(segWrite(0, a2) == 0);
  CHECK_EQ(segsCfg.segments[0].endLed, (uint16_t)5);
}

TEST(seg_limit_is_enforced) {
  resetAll();
  for (int i = 0; i < MAX_SEGMENTS; i++) {
    PhysicalSegment s;
    s.startLed = i * 10;
    s.endLed = i * 10 + 5;
    CHECK(segWrite(-1, s) == i);
  }
  PhysicalSegment extra;
  extra.startLed = 900;
  extra.endLed = 910;
  CHECK(segWrite(-1, extra) < 0);
  CHECK_EQ(segsCfg.count, (byte)MAX_SEGMENTS);
}

TEST(seg_delete_shifts_indices) {
  resetAll();
  PhysicalSegment a, b, c;
  a.startLed = 0; a.endLed = 9;
  b.startLed = 10; b.endLed = 19;
  c.startLed = 20; c.endLed = 29;
  segWrite(-1, a); segWrite(-1, b); segWrite(-1, c);
  CHECK(segDelete(0));
  CHECK_EQ(segsCfg.count, (byte)2);
  CHECK_EQ(segsCfg.segments[0].startLed, (uint16_t)10);
}

TEST(seg_saved_sorted_by_start_regardless_of_insertion_order) {
  resetAll();
  PhysicalSegment b, a;
  b.startLed = 100; b.endLed = 199;
  a.startLed = 0; a.endLed = 99;
  segWrite(-1, b);
  segWrite(-1, a);
  CHECK_EQ(segsCfg.segments[0].startLed, (uint16_t)0);
  CHECK_EQ(segsCfg.segments[1].startLed, (uint16_t)100);
}

TEST(seg_sanitize_handles_garbage_like_other_blocks) {
  resetAll();
  segsCfg.count = 200;   // явне сміття
  segsSanitize();
  CHECK_EQ(segsCfg.count, (byte)0);
}

TEST(seg_count_beyond_warns_without_deleting) {
  resetAll();
  PhysicalSegment a, b;
  a.startLed = 0; a.endLed = 99;
  b.startLed = 400; b.endLed = 449;
  segWrite(-1, a); segWrite(-1, b);
  CHECK_EQ(segsCountBeyond(450), 0);
  CHECK_EQ(segsCountBeyond(400), 1);   // b (400-449) виходить за нову межу 400
  CHECK_EQ(segsCfg.count, (byte)2);     // нічого не видалено - лише підрахунок
}

// ================= вивід: приклад власника 1-100 RGB/101-200 GBR/201-400 BGR/401-450 RGB =================
TEST(colorder_example_1_100_rgb_101_200_gbr_201_400_bgr_401_450_rgb) {
  resetAll();
  setupStrip(450);
  colorOrder.order = ORDER_GRB;   // глобальний - на покритий ділянками діапазон не впливає
  PhysicalSegment s1; s1.startLed = 0;   s1.endLed = 99;  s1.order = 0;           // RGB
  PhysicalSegment s2; s2.startLed = 100; s2.endLed = 199; s2.order = 3;           // GBR (ORDER_PERM[3]={1,2,0})
  PhysicalSegment s3; s3.startLed = 200; s3.endLed = 399; s3.order = 5;           // BGR (ORDER_PERM[5]={2,1,0})
  PhysicalSegment s4; s4.startLed = 400; s4.endLed = 449; s4.order = 0;           // RGB
  CHECK(segWrite(-1, s1) >= 0);
  CHECK(segWrite(-1, s2) >= 0);
  CHECK(segWrite(-1, s3) >= 0);
  CHECK(segWrite(-1, s4) >= 0);
  ledsShow(100);
  CHECK(stripObj.sent[0] == CRGB(10, 20, 30));     // RGB
  CHECK(stripObj.sent[100] == CRGB(20, 30, 10));   // GBR: physical(G,B,R) = (leds.g,leds.b,leds.r)
  CHECK(stripObj.sent[200] == CRGB(30, 20, 10));   // BGR: physical(B,G,R)
  CHECK(stripObj.sent[400] == CRGB(10, 20, 30));   // RGB знову
  for (int i = 0; i < 450; i++) CHECK(leds[i] == CRGB(10, 20, 30));   // буфер завжди повертається до канонічного
}

// межі точно на стиках сегментів прикладу вище: 1/100/101/200/201/400/401/450 (нумерація власника з 1 - тут 0-based)
TEST(colorder_boundaries_of_the_owner_example) {
  resetAll();
  setupStrip(450);
  PhysicalSegment s1; s1.startLed = 0;   s1.endLed = 99;  s1.order = 0;
  PhysicalSegment s2; s2.startLed = 100; s2.endLed = 199; s2.order = 3;
  PhysicalSegment s3; s3.startLed = 200; s3.endLed = 399; s3.order = 5;
  PhysicalSegment s4; s4.startLed = 400; s4.endLed = 449; s4.order = 0;
  segWrite(-1, s1); segWrite(-1, s2); segWrite(-1, s3); segWrite(-1, s4);
  ledsShow(100);
  const int bounds[] = {0, 99, 100, 199, 200, 399, 400, 449};
  const CRGB expect[] = {
    CRGB(10, 20, 30), CRGB(10, 20, 30),     // LED 1,100 (0-based 0,99) - s1 RGB
    CRGB(20, 30, 10), CRGB(20, 30, 10),     // LED 101,200 - s2 GBR
    CRGB(30, 20, 10), CRGB(30, 20, 10),     // LED 201,400 - s3 BGR
    CRGB(10, 20, 30), CRGB(10, 20, 30),     // LED 401,450 - s4 RGB
  };
  for (int k = 0; k < 8; k++) CHECK(stripObj.sent[bounds[k]] == expect[k]);
}

TEST(colorder_uncovered_led_uses_global_order) {
  resetAll();
  setupStrip(300);
  colorOrder.order = ORDER_GRB;
  PhysicalSegment s; s.startLed = 0; s.endLed = 99; s.order = 0;   // лише перші 100 покриті
  segWrite(-1, s);
  ledsShow(100);
  CHECK(stripObj.sent[0] == CRGB(10, 20, 30));     // RGB (ділянка)
  CHECK(stripObj.sent[150] == CRGB(20, 10, 30));   // непокритий - глобальний GRB
}

TEST(colorder_without_any_segment_behaves_like_cycle02) {
  resetAll();
  setupStrip(100);
  colorOrder.order = ORDER_GRB;
  ledsShow(100);
  CHECK(stripObj.sent[0] == CRGB(20, 10, 30));   // суцільний глобальний порядок, як і раніше
}

TEST(colorder_works_at_1000_leds_with_segments) {
  resetAll();
  setupStrip(1000);
  PhysicalSegment s; s.startLed = 500; s.endLed = 999; s.order = 5;   // BGR на другу половину
  segWrite(-1, s);
  ledsShow(100);
  // непокрита перша половина - глобальний порядок (за замовчуванням ORDER_GRB(2)): physical(G,R,B)
  CHECK(stripObj.sent[0] == CRGB(20, 10, 30));
  CHECK(stripObj.sent[999] == CRGB(30, 20, 10));     // покрита ділянкою - BGR
}

// ================= ledsShowZones делегує в ledsShow (однаковий вивід у Global і Zones) =================
TEST(ledsShowZones_uses_segments_the_same_way_as_global) {
  resetAll();
  setupStrip(200);
  PhysicalSegment s; s.startLed = 0; s.endLed = 99; s.order = 5;   // BGR
  segWrite(-1, s);
  zonesCfg.mode = ZONES_MODE_ZONES;
  zoneWrite(-1, makeZone("Z", 0, 199));
  ledsShowZones(100);
  CHECK(stripObj.sent[0] == CRGB(30, 20, 10));   // BGR застосувався і в режимі Zones
}

// ================= міграція Zone.order -> PhysicalSegment (QA-аудит п.5) =================
TEST(segs_migrate_from_zones_with_non_global_order_preserves_output) {
  resetAll();
  cfg.ledAm = 450;
  colorOrder.order = ORDER_GRB;
  Zone a = makeZone("Ялинка", 0, 399);
  a.order = ORDER_GRB;         // співпадає з глобальним - ділянка не потрібна
  Zone b = makeZone("Зірка", 400, 449);
  b.order = 5;                  // BGR, відмінний від глобального - має мігрувати
  zoneWrite(-1, a);
  zoneWrite(-1, b);
  zonesCfg.mode = ZONES_MODE_ZONES;
  CHECK_EQ(segsCfg.count, (byte)0);
  segsMigrateFromZones();
  CHECK_EQ(segsCfg.count, (byte)1);
  CHECK_EQ(segsCfg.segments[0].startLed, (uint16_t)400);
  CHECK_EQ(segsCfg.segments[0].endLed, (uint16_t)449);
  CHECK_EQ(segsCfg.segments[0].order, (byte)5);
  // фактичний колір виводу лишився ідентичним: до міграції колір визначав (уже недіючий) z.order, тепер -
  // мігрований сегмент з тим самим порядком на тому самому діапазоні.
  setupStrip(450);
  ledsShow(100);
  CHECK(stripObj.sent[400] == CRGB(30, 20, 10));   // BGR на зоні "Зірка", як і було з Zone.order=5 до Cycle 03в
  CHECK(stripObj.sent[0] == CRGB(20, 10, 30));      // "Ялинка" - глобальний GRB (без змін)
}

TEST(segs_migrate_is_a_noop_when_more_than_max_segments_would_be_needed) {
  resetAll();
  cfg.ledAm = 1000;
  colorOrder.order = ORDER_GRB;
  for (int i = 0; i < MAX_ZONES; i++) {
    Zone z = makeZone("Z", i * 10, i * 10 + 5);
    z.order = (i % (ORDER_COUNT - 1)) + 1;   // усі відмінні від глобального (0 зарезервовано під можливий збіг)
    zoneWrite(-1, z);
  }
  zonesCfg.mode = ZONES_MODE_ZONES;
  segsMigrateFromZones();
  CHECK_EQ(segsCfg.count, (byte)MAX_SEGMENTS);   // решта зон лишається без ділянки (задокументована межа)
}

TEST(segs_migrate_skips_global_mode_and_disabled_zones) {
  resetAll();
  cfg.ledAm = 450;
  colorOrder.order = ORDER_GRB;
  Zone z = makeZone("Z", 0, 99);
  z.order = 5;
  zoneWrite(-1, z);
  zonesCfg.mode = ZONES_MODE_GLOBAL;
  segsMigrateFromZones();
  CHECK_EQ(segsCfg.count, (byte)0);
  zonesCfg.mode = ZONES_MODE_ZONES;
  zonesCfg.zones[0].flags &= ~ZONE_FLAG_ENABLED;
  segsMigrateFromZones();
  CHECK_EQ(segsCfg.count, (byte)0);
}

// ================= безпечний тест кольорів (ledtest.ino) =================
TEST(ledtest_manual_lights_target_at_reduced_brightness_and_pauses_effects) {
  resetAll();
  setupStrip(100);
  cfg.power = true;
  CHECK(ledTestStartManual(LEDTEST_T_ALL, 0, 0, LEDTEST_C_RED));
  ledTestRender();
  for (int i = 0; i < 100; i++) CHECK(leds[i] == CRGB::Red);
  CHECK_EQ(ledTestMode, (byte)LEDTEST_MANUAL);
}

TEST(ledtest_segment_target_lights_only_its_range) {
  resetAll();
  setupStrip(100);
  PhysicalSegment s; s.startLed = 20; s.endLed = 29;
  segWrite(-1, s);
  CHECK(ledTestStartManual(LEDTEST_T_SEGMENT, 0, 0, LEDTEST_C_GREEN));
  ledTestRender();
  CHECK(leds[19] == CRGB());
  CHECK(leds[20] == CRGB::Green);
  CHECK(leds[29] == CRGB::Green);
  CHECK(leds[30] == CRGB());
}

TEST(ledtest_single_led_target) {
  resetAll();
  setupStrip(50);
  CHECK(ledTestStartManual(LEDTEST_T_LED, 25, 0, LEDTEST_C_BLUE));
  ledTestRender();
  CHECK(leds[24] == CRGB());
  CHECK(leds[25] == CRGB::Blue);
  CHECK(leds[26] == CRGB());
}

TEST(ledtest_off_color_is_black) {
  resetAll();
  setupStrip(50);
  CHECK(ledTestStartManual(LEDTEST_T_ALL, 0, 0, LEDTEST_C_OFF));
  ledTestRender();
  for (int i = 0; i < 50; i++) CHECK(leds[i] == CRGB());
}

TEST(ledtest_next_prev_color_cycle) {
  resetAll();
  CHECK(ledTestSetColor(LEDTEST_C_RED));
  ledTestNextColor();
  CHECK_EQ(ledTestColor, (byte)LEDTEST_C_GREEN);
  ledTestPrevColor();
  ledTestPrevColor();
  CHECK_EQ(ledTestColor, (byte)LEDTEST_C_OFF);   // по колу назад з RED
}

TEST(ledtest_auto_sequence_advances_by_step_and_can_pause) {
  resetAll();
  setupStrip(10);
  CHECK(ledTestStartAuto(500));
  CHECK_EQ(ledTestColor, (byte)LEDTEST_C_RED);
  fakeMillis() += 600;
  ledTestRender();
  CHECK_EQ(ledTestColor, (byte)LEDTEST_C_GREEN);
  ledTestPause();
  fakeMillis() += 600;
  ledTestRender();
  CHECK_EQ(ledTestColor, (byte)LEDTEST_C_GREEN);   // на паузі - не перемкнулось
  ledTestResume();
  fakeMillis() += 600;
  ledTestRender();
  CHECK_EQ(ledTestColor, (byte)LEDTEST_C_BLUE);
}

TEST(ledtest_alt_alternates_between_two_segments_steadily) {
  resetAll();
  setupStrip(100);
  PhysicalSegment a; a.startLed = 0; a.endLed = 9;
  PhysicalSegment b; b.startLed = 50; b.endLed = 59;
  segWrite(-1, a); segWrite(-1, b);
  CHECK(ledTestStartAlt(0, 1));
  ledTestStepMs = 300;
  ledTestRender();
  bool aLit0 = leds[0] == CRGB::White, bLit0 = leds[50] == CRGB::White;
  CHECK(aLit0 != bLit0);   // рівно одна зі сторін активна
  ledTestRender();          // без проходу таймера - та сама сторона (стан стабільний між кадрами)
  CHECK_EQ(leds[0] == CRGB::White, aLit0);
  fakeMillis() += 400;
  ledTestRender();
  CHECK(leds[0] == CRGB::White != aLit0 || leds[50] == CRGB::White != bLit0);   // перемкнулось
}

TEST(ledtest_boundary_first_last_whole_and_move) {
  resetAll();
  setupStrip(100);
  PhysicalSegment s; s.startLed = 20; s.endLed = 29;
  segWrite(-1, s);
  CHECK(ledTestFirstLed(0));
  CHECK_EQ(ledTestTargetType, (byte)LEDTEST_T_LED);
  CHECK_EQ(ledTestA, (int16_t)20);
  CHECK(ledTestLastLed(0));
  CHECK_EQ(ledTestA, (int16_t)29);
  CHECK(ledTestMoveLed(1));
  CHECK_EQ(ledTestA, (int16_t)30);   // крок вперед від останнього LED ділянки (29) - просто наступний LED стрічки
  CHECK(ledTestWholeSegment(0));
  CHECK_EQ(ledTestTargetType, (byte)LEDTEST_T_SEGMENT);
  CHECK(ledTestManualLed(5));
  CHECK_EQ(ledTestA, (int16_t)5);
  CHECK(ledTestMoveLed(-1));
  CHECK_EQ(ledTestA, (int16_t)4);
  CHECK(!ledTestManualLed(1000));   // за межею cfg.ledAm
}

TEST(ledtest_timeout_restores_normal_operation) {
  resetAll();
  setupStrip(10);
  CHECK(ledTestStartManual(LEDTEST_T_ALL, 0, 0, LEDTEST_C_RED));
  fakeMillis() += 121000;   // > LEDTEST_TIMEOUT_MS
  ledTestCheckTimeout();
  CHECK_EQ(ledTestMode, (byte)LEDTEST_OFF);
}

TEST(ledtest_paused_mode_does_not_time_out) {
  resetAll();
  setupStrip(10);
  CHECK(ledTestStartManual(LEDTEST_T_ALL, 0, 0, LEDTEST_C_RED));
  ledTestPause();
  fakeMillis() += 121000;
  ledTestCheckTimeout();
  CHECK_EQ(ledTestMode, (byte)LEDTEST_MANUAL);   // на паузі тайм-аут не спрацьовує
}

// ================= майстер калібрування RGB (rgbwizard.ino) =================
TEST(wizard_success_determines_order_and_saves_after_confirm) {
  resetAll();
  setupStrip(50);
  CHECK(wizStart(0, 9, "Тест"));
  CHECK_EQ(wiz.step, (byte)WIZ_STEP_CHANNEL);
  wizRenderChannel();
  CHECK(leds[0] == CRGB(255, 0, 0));   // канал 0 - канонічний R, в обхід мапінгу
  CHECK(wizAnswer(WIZ_ANS_GREEN));     // фізичний канал 0 насправді світить зелений
  wizRenderChannel();
  CHECK(leds[0] == CRGB(0, 255, 0));   // канал 1 - канонічний G
  CHECK(wizAnswer(WIZ_ANS_RED));       // канал 1 світить червоний
  CHECK(wizAnswer(WIZ_ANS_BLUE));      // канал 2 світить синій (без суперечності)
  CHECK_EQ(wiz.step, (byte)WIZ_STEP_CONFIRM);
  // answers = {GREEN(1), RED(0), BLUE(2)} -> порядок, де physical[0]=G,[1]=R,[2]=B -> ORDER_PERM index з p={1,0,2} = GRB(2)
  CHECK_EQ(wiz.proposedOrder, (byte)ORDER_GRB);
  CHECK_EQ(ledTestMode, (byte)LEDTEST_MANUAL);   // контрольний тест запущено автоматично
  ledTestRender();
  CHECK(leds[0] == CRGB::Red);   // контрольний тест - канонічний червоний (реальний запропонований порядок)
  CHECK(wizConfirm(true));
  CHECK_EQ(segsCfg.count, (byte)1);
  CHECK_EQ(segsCfg.segments[0].order, (byte)ORDER_GRB);
  CHECK_EQ(wiz.step, (byte)WIZ_STEP_IDLE);
}

TEST(wizard_duplicate_color_answer_is_a_contradiction_and_aborts) {
  resetAll();
  CHECK(wizStart(0, 9, "X"));
  CHECK(wizAnswer(WIZ_ANS_RED));
  CHECK(!wizAnswer(WIZ_ANS_RED));   // той самий колір двічі - суперечність
  CHECK_EQ(wiz.step, (byte)WIZ_STEP_IDLE);
  CHECK_EQ(segsCfg.count, (byte)0);
}

TEST(wizard_none_multi_nonuniform_other_abort_without_saving) {
  for (byte ans : {WIZ_ANS_NONE, WIZ_ANS_MULTI, WIZ_ANS_NONUNIFORM, WIZ_ANS_OTHER}) {
    resetAll();
    CHECK(wizStart(0, 9, "X"));
    CHECK(!wizAnswer(ans));
    CHECK_EQ(wiz.step, (byte)WIZ_STEP_IDLE);
    CHECK_EQ(segsCfg.count, (byte)0);
  }
}

TEST(wizard_rejecting_confirmation_does_not_save_and_allows_retry) {
  resetAll();
  setupStrip(50);
  wizStart(0, 9, "X");
  wizAnswer(WIZ_ANS_RED);
  wizAnswer(WIZ_ANS_GREEN);
  wizAnswer(WIZ_ANS_BLUE);
  CHECK_EQ(wiz.step, (byte)WIZ_STEP_CONFIRM);
  CHECK(!wizConfirm(false));
  CHECK_EQ(segsCfg.count, (byte)0);
  CHECK_EQ(wiz.step, (byte)WIZ_STEP_IDLE);
  CHECK_EQ(ledTestMode, (byte)LEDTEST_OFF);   // контрольний тест завершено, ефекти не заблоковано назавжди
  CHECK(wizStart(0, 9, "X"));                  // повторний запуск можливий
}

TEST(wizard_cancel_stops_everything_cleanly) {
  resetAll();
  setupStrip(50);
  wizStart(0, 9, "X");
  wizCancel();
  CHECK_EQ(wiz.step, (byte)WIZ_STEP_IDLE);
  CHECK_EQ(ledTestMode, (byte)LEDTEST_OFF);
}

TEST(wizard_bypasses_configured_order_during_channel_test) {
  resetAll();
  setupStrip(50);
  // той самий діапазон, що й майстер (0-49) - повторна калібровка вже існуючої ділянки, не перетин з іншою
  // (wizStart від Cycle 03в-правок відмовляє на реальному перетині з ІНШОЮ ділянкою - segOverlapsOtherThanExact)
  PhysicalSegment s; s.startLed = 0; s.endLed = 49; s.order = 5;   // BGR на весь діапазон, що тестуємо
  segWrite(-1, s);
  CHECK(wizStart(0, 49, "X"));
  wizRenderChannel();
  ledsShow(100);
  CHECK(stripObj.sent[0] == CRGB(255, 0, 0));   // bypass - фізичний байт 0 = канонічний R, попри збережений BGR
}

// ================= API (web.ino) =================
TEST(api_segments_crud) {
  resetAll();
  cfg.ledAm = 450;
  Resp r = webPost("/api/segments", {{"name", "A"}, {"start", "0"}, {"end", "99"}, {"order", "0"}});
  CHECK_EQ(r.code, 200);
  CHECK_EQ(segsCfg.count, (byte)1);
  r = webPost("/api/segments", {{"name", "B"}, {"start", "50"}, {"end", "150"}, {"order", "0"}});
  CHECK_EQ(r.code, 409);   // перетин
  r = webGet("/api/segments");
  CHECK_EQ(r.code, 200);
  CHECK(r.body.find("\"count\":1") != std::string::npos);
  r = webPost("/api/segments", {{"i", "0"}, {"order", "5"}});
  CHECK_EQ(r.code, 200);
  CHECK_EQ(segsCfg.segments[0].order, (byte)5);
  r = webPost("/api/segments/delete", {{"i", "0"}});
  CHECK_EQ(r.code, 200);
  CHECK_EQ(segsCfg.count, (byte)0);
}

TEST(api_segments_check_warns_without_deleting) {
  resetAll();
  cfg.ledAm = 450;
  webPost("/api/segments", {{"name", "A"}, {"start", "400"}, {"end", "449"}, {"order", "0"}});
  Resp r = webGet("/api/segments/check", {{"ledAm", "400"}});
  CHECK_EQ(r.code, 200);
  CHECK(r.body.find("\"beyond\":1") != std::string::npos);
}

TEST(api_ledtest_start_color_auto_stop) {
  resetAll();
  cfg.ledAm = 100;
  Resp r = webPost("/api/ledtest/start", {{"target", "0"}, {"a", "0"}, {"color", "0"}});
  CHECK_EQ(r.code, 200);
  CHECK_EQ(ledTestMode, (byte)LEDTEST_MANUAL);
  r = webPost("/api/ledtest/next");
  CHECK_EQ(r.code, 200);
  CHECK_EQ(ledTestColor, (byte)LEDTEST_C_GREEN);
  r = webPost("/api/ledtest/auto", {{"step", "500"}});
  CHECK_EQ(r.code, 200);
  CHECK_EQ(ledTestMode, (byte)LEDTEST_AUTO);
  r = webPost("/api/ledtest/bright", {{"pct", "25"}});
  CHECK_EQ(r.code, 200);
  CHECK_EQ(ledTestBrightPct, (byte)25);
  r = webPost("/api/ledtest/stop");
  CHECK_EQ(r.code, 200);
  CHECK_EQ(ledTestMode, (byte)LEDTEST_OFF);
}

TEST(api_ledtest_boundary_routes) {
  resetAll();
  cfg.ledAm = 100;
  webPost("/api/segments", {{"name", "S"}, {"start", "20"}, {"end", "29"}, {"order", "0"}});
  Resp r = webPost("/api/ledtest/boundary", {{"action", "first"}, {"seg", "0"}});
  CHECK_EQ(r.code, 200);
  CHECK_EQ(ledTestA, (int16_t)20);
  r = webPost("/api/ledtest/boundary", {{"action", "next"}});
  CHECK_EQ(r.code, 200);
  CHECK_EQ(ledTestA, (int16_t)21);
}

TEST(api_wizard_full_flow) {
  resetAll();
  cfg.ledAm = 50;
  stripObj.setLeds(leds, LED_MAX);
  Resp r = webPost("/api/wizard/start", {{"start", "0"}, {"end", "9"}, {"name", "Тест"}});
  CHECK_EQ(r.code, 200);
  r = webPost("/api/wizard/answer", {{"ans", "1"}});   // GREEN
  CHECK_EQ(r.code, 200);
  r = webPost("/api/wizard/answer", {{"ans", "0"}});   // RED
  r = webPost("/api/wizard/answer", {{"ans", "2"}});   // BLUE
  CHECK(r.body.find("\"step\":2") != std::string::npos);   // WIZ_STEP_CONFIRM
  r = webPost("/api/wizard/confirm", {{"ok", "1"}});
  CHECK_EQ(r.code, 200);
  CHECK(r.body.find("\"saved\":1") != std::string::npos);
  CHECK_EQ(segsCfg.count, (byte)1);
}

TEST(api_wizard_cancel_route) {
  resetAll();
  webPost("/api/wizard/start", {{"start", "0"}, {"end", "9"}, {"name", "X"}});
  Resp r = webPost("/api/wizard/cancel");
  CHECK_EQ(r.code, 200);
  CHECK_EQ(wiz.step, (byte)WIZ_STEP_IDLE);
}
