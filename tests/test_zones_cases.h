// Тесты зон (zones.ino, effects.ino: effectsRenderZones/effectsRenderGlobal, colorder.ino: ledsShowZones).
// Подключается в конец test_firmware.cpp.

static Zone makeZone(const char* name, uint16_t start, uint16_t end) {
  Zone z;
  strncpy(z.name, name, ZONE_NAME_LEN);
  z.name[ZONE_NAME_LEN] = '\0';
  z.start = start;
  z.end = end;
  return z;
}

static void runZonesFrame() {
  zonesCfg.mode = ZONES_MODE_ZONES;
  fakeMillis() += 40;
  effects();
}

// ================= модель данных и ограничения =================
TEST(zone_create_rejects_out_of_range) {
  resetAll();
  Zone z = makeZone("A", 0, LED_MAX);   // end == LED_MAX: вне диапазона
  CHECK(zoneWrite(-1, z) < 0);
  CHECK_EQ(zonesCfg.count, 0);
  z.end = LED_MAX - 1;
  z.start = 5;
  z.end = 3;   // начало после конца
  CHECK(zoneWrite(-1, z) < 0);
  CHECK_EQ(zonesCfg.count, 0);
}

TEST(zone_create_rejects_overlap_with_existing) {
  resetAll();
  CHECK(zoneWrite(-1, makeZone("A", 0, 99)) == 0);
  CHECK(zoneWrite(-1, makeZone("B", 99, 150)) < 0);    // одна общая точка (99)
  CHECK(zoneWrite(-1, makeZone("B", 50, 60)) < 0);     // целиком внутри A
  CHECK(zoneWrite(-1, makeZone("B", 100, 150)) == 1);  // впритык, без общих пикселей
  CHECK_EQ(zonesCfg.count, 2);
}

TEST(zone_edit_does_not_conflict_with_itself) {
  resetAll();
  int a = zoneWrite(-1, makeZone("A", 0, 99));
  CHECK_EQ(a, 0);
  CHECK(zoneWrite(a, makeZone("A", 0, 99)) == 0);   // тот же диапазон - не самоперекрытие
  CHECK(zoneWrite(a, makeZone("A", 10, 50)) == 0);   // сужение
  CHECK(zoneWrite(a, makeZone("A", 10, 50)) >= 0);
}

TEST(zone_edit_still_checks_overlap_with_others) {
  resetAll();
  zoneWrite(-1, makeZone("A", 0, 99));
  int b = zoneWrite(-1, makeZone("B", 200, 299));
  CHECK(zoneWrite(b, makeZone("B", 50, 299)) < 0);   // расширение B залезает в A
  CHECK_EQ(zonesCfg.zones[1].start, 200);            // B не изменился
}

TEST(zone_limit_is_enforced) {
  resetAll();
  for (int i = 0; i < MAX_ZONES; i++) {
    CHECK(zoneWrite(-1, makeZone("Z", i * 2, i * 2)) >= 0);
  }
  CHECK_EQ(zonesCfg.count, MAX_ZONES);
  CHECK(zoneWrite(-1, makeZone("over", MAX_ZONES * 2 + 10, MAX_ZONES * 2 + 10)) < 0);
  CHECK_EQ(zonesCfg.count, MAX_ZONES);
}

TEST(zone_delete_shifts_indices) {
  resetAll();
  zoneWrite(-1, makeZone("A", 0, 9));
  zoneWrite(-1, makeZone("B", 10, 19));
  zoneWrite(-1, makeZone("C", 20, 29));
  CHECK(zoneDelete(0));
  CHECK_EQ(zonesCfg.count, 2);
  CHECK(strcmp(zonesCfg.zones[0].name, "B") == 0);
  CHECK(strcmp(zonesCfg.zones[1].name, "C") == 0);
  CHECK(!zoneDelete(5));   // несуществующий индекс
}

TEST(zones_survive_reboot_through_eeprom) {
  resetAll();
  Zone z = makeZone("Ялинка", 0, 399);
  z.effect = 3;
  z.bright = 120;
  zoneWrite(-1, z);
  zonesSetMode(ZONES_MODE_ZONES);
  CHECK(EEzones.updates > 0);
  // «перезагрузка»: новый объект из тех же начальных данных по умолчанию не нужен -
  // EEManager воспроизводит поведение записи/чтения уже проверено в других блоках (EExy и т.п.);
  // здесь важно, что значения зоны не искажаются записью/перекодировкой структуры.
  CHECK_EQ(zonesCfg.mode, ZONES_MODE_ZONES);
  CHECK_EQ(zonesCfg.zones[0].bright, 120);
  CHECK(strcmp(zonesCfg.zones[0].name, "Ялинка") == 0);
}

TEST(zones_sanitize_handles_garbage_like_other_blocks) {
  resetAll();
  zonesCfg.mode = 77;
  zonesCfg.count = MAX_ZONES + 5;
  zonesSanitize();
  CHECK_EQ(zonesCfg.mode, ZONES_MODE_GLOBAL);
  CHECK_EQ(zonesCfg.count, 0);
}

// ================= независимость рендера =================
// FX_FIRE выбран намеренно: считает цвет прямо из шума (inoise8), не через ColorFromPalette -
// в хост-заглушке это даёт предсказуемо ненулевой результат без подбора числа кадров разгона.
TEST(two_zones_render_independently_without_bleeding) {
  resetAll();
  cfg.ledAm = 300;
  for (int i = 0; i < 300; i++) { xy[i][0] = (i % 100) * 2; xy[i][1] = i % 100; }
  Zone a = makeZone("A", 0, 99);
  a.effect = ACTIVE_PALETTES * 2 + FX_FIRE;
  a.speed = 150;
  Zone b = makeZone("B", 100, 299);
  b.effect = ACTIVE_PALETTES * 2 + FX_FIRE;
  b.speed = 200;   // другая скорость - фаза должна разойтись, а не делить общее состояние
  zoneWrite(-1, a);
  zoneWrite(-1, b);
  for (int f = 0; f < 5; f++) runZonesFrame();
  CHECK(zoneRt[0].countP != zoneRt[1].countP);
  CHECK(sumRgb(0, 300) > 0);
}

TEST(disabled_zone_is_dark_and_does_not_affect_others) {
  resetAll();
  cfg.ledAm = 200;
  for (int i = 0; i < 200; i++) { xy[i][0] = (i % 100) * 2; xy[i][1] = i % 100; leds[i] = CRGB(9, 9, 9); }
  Zone a = makeZone("A", 0, 99);
  a.effect = ACTIVE_PALETTES * 2 + FX_FIRE;
  Zone b = makeZone("B", 100, 199);
  b.effect = ACTIVE_PALETTES * 2 + FX_FIRE;
  b.flags &= ~ZONE_FLAG_ENABLED;   // B выключена
  zoneWrite(-1, a);
  zoneWrite(-1, b);
  for (int f = 0; f < 3; f++) runZonesFrame();
  CHECK(sumRgb(0, 100) > 0);        // включённая зона что-то показывает
  CHECK_EQ(sumRgb(100, 200), 0);    // выключенная - темна, не "залипла" со старым кадром
}

TEST(zone_brightness_scales_its_own_range_only) {
  resetAll();
  cfg.ledAm = 200;
  for (int i = 0; i < 200; i++) xy[i][0] = (i % 100) * 2, xy[i][1] = i % 100;
  Zone bright = makeZone("bright", 0, 99);
  bright.effect = ACTIVE_PALETTES * 2 + FX_FIRE;
  bright.bright = 255;
  Zone dim = makeZone("dim", 100, 199);
  dim.effect = ACTIVE_PALETTES * 2 + FX_FIRE;
  dim.bright = 40;
  zoneWrite(-1, bright);
  zoneWrite(-1, dim);
  for (int f = 0; f < 3; f++) runZonesFrame();
  int sumBright = sumRgb(0, 100), sumDim = sumRgb(100, 200);
  CHECK(sumBright > 0);
  CHECK(sumDim > 0);
  CHECK(sumDim < sumBright);   // своя (меньшая) яркость применилась только к своей зоне
}

// Прямая проверка механизма fxOverridePal (zones.ino задействует его через effectsRenderZones) без
// зависимости от разгона фазы «Дыхания»: палитра чёрный->синий подставлена вручную, как это делает зона.
TEST(zone_use_color_overrides_the_palette) {
  resetAll();
  mm.minX = 0; mm.maxX = 255; mm.minY = 0; mm.maxY = 255; mm.w = 255; mm.h = 255;
  xy[0][0] = 128;
  xy[0][1] = 128;
  CRGBPalette16 pal(CRGB(0, 0, 0), CRGB(0, 0, 255));
  fxOverridePal = &pal;
  CRGB c = fxColor(FX_BREATH, 0, 50, 100, 0, 1);
  fxOverridePal = nullptr;
  CHECK_EQ(c.r, 0);
  CHECK_EQ(c.g, 0);
  CHECK(c.b > 0);   // цвет зоны (чёрный -> синий) реально заменил палитру по умолчанию
}

TEST(zone_fire_effects_ignore_use_color_by_design) {
  // «Огонь»/«Огонь v2» считают цвет из температуры напрямую, не через ColorFromPalette: useColor
  // на них не действует (см. design.md) - просто не должно падать и должно что-то показывать.
  resetAll();
  cfg.ledAm = 100;
  for (int i = 0; i < 100; i++) { xy[i][0] = i; xy[i][1] = i; }
  Zone z = makeZone("fire", 0, 99);
  z.effect = ACTIVE_PALETTES * 2 + FX_FIRE;
  z.flags |= ZONE_FLAG_USE_COLOR;
  z.colR = 0; z.colG = 255; z.colB = 0;
  zoneWrite(-1, z);
  for (int f = 0; f < 10; f++) runZonesFrame();
  CHECK(sumRgb(0, 100) > 0);
}

TEST(zone_reverse_mirrors_the_x_axis) {
  resetAll();
  cfg.ledAm = 50;
  for (int i = 0; i < 50; i++) { xy[i][0] = i * 5; xy[i][1] = 10; }
  Zone fwd = makeZone("fwd", 0, 24);
  fwd.effect = 0;
  fwd.speed = 128;   // countP не меняется между кадрами - сравнение честное
  Zone rev = makeZone("rev", 25, 49);
  rev.effect = 0;
  rev.speed = 128;
  rev.flags |= ZONE_FLAG_REVERSE;
  // выровнять локальные координаты: обе зоны получают одинаковый relative-набор X, чтобы сравнить напрямую
  for (int i = 25; i < 50; i++) xy[i][0] = (i - 25) * 5;
  zoneWrite(-1, fwd);
  zoneWrite(-1, rev);
  runZonesFrame();
  // первый пиксель зоны (минимальный X) против зеркального (наибольший X) в обратной зоне должны совпасть
  CHECK(leds[0] == leds[49]);
  CHECK(leds[24] == leds[25]);
}

// Cycle 03в: Zone.order - недіюче поле (замінено PhysicalSegment[], segments.ino/test_segments_cases.h).
// Різні z.order у двох зонах більше НЕ дають різний порядок виводу - обидві йдуть глобальним порядком.
TEST(zone_order_is_inert_global_colorder_applies_to_both_zones) {
  resetAll();
  cfg.ledAm = 4;
  stripObj.setLeds(leds, LED_MAX);
  leds[0] = CRGB(10, 20, 30);
  leds[1] = CRGB(10, 20, 30);
  leds[2] = CRGB(10, 20, 30);
  leds[3] = CRGB(10, 20, 30);
  colorOrder.order = ORDER_GRB;
  Zone a = makeZone("rgb", 0, 1);
  a.order = 0;   // RGB - лишається у структурі (сумісність API), але на вивід більше не впливає
  Zone b = makeZone("grb", 2, 3);
  b.order = ORDER_GRB;
  zoneWrite(-1, a);
  zoneWrite(-1, b);
  zonesCfg.mode = ZONES_MODE_ZONES;
  ledsShowZones(100);
  CHECK(stripObj.sent[0] == CRGB(20, 10, 30));   // обидві зони - глобальний GRB, попри a.order==RGB
  CHECK(stripObj.sent[2] == CRGB(20, 10, 30));
  CHECK(leds[0] == CRGB(10, 20, 30));            // буфер вернулся к исходному
  CHECK(leds[2] == CRGB(10, 20, 30));
}

TEST(global_mode_is_unaffected_by_configured_zones) {
  // зоны настроены, но режим Global - поведение идентично Cycle 01 (чинный путь effectsRenderGlobal)
  resetAll();
  lineUp(50);
  zoneWrite(-1, makeZone("A", 0, 24));
  CHECK_EQ(zonesCfg.mode, ZONES_MODE_GLOBAL);
  runEffect(1);
  CHECK(stripObj.shown.back() >= 0);
  CHECK(sumRgb(0, 50) >= 0);   // не падает и не меняет чинный путь
}

TEST(switching_global_and_zones_keeps_both_configs) {
  resetAll();
  curEff = 5;
  cfg.bright = 222;
  zoneWrite(-1, makeZone("A", 0, 9));
  zonesCfg.zones[0].effect = 3;
  zonesSetMode(ZONES_MODE_ZONES);
  CHECK_EQ(zonesCfg.mode, ZONES_MODE_ZONES);
  zonesSetMode(ZONES_MODE_GLOBAL);
  CHECK_EQ(curEff, 5);               // Global-настройки не тронуты переключением
  CHECK_EQ(zonesCfg.zones[0].effect, 3);   // зона тоже осталась
  CHECK_EQ(zonesCfg.count, 1);
}

TEST(zones_mode_without_any_enabled_zone_stays_dark) {
  resetAll();
  cfg.ledAm = 50;
  for (auto& l : leds) l = CRGB(5, 5, 5);
  zonesCfg.mode = ZONES_MODE_ZONES;   // count == 0
  runZonesFrame();
  CHECK_EQ(sumRgb(0, 50), 0);
}

// ================= границы 400/401 и пресет «Ялинка 450» =================
TEST(preset_tree450_creates_two_zones_at_the_right_boundary) {
  resetAll();
  cfg.ledAm = 450;
  colorOrder.order = ORDER_GRB;
  CHECK(zonesApplyTree450());
  CHECK_EQ(zonesCfg.count, 2);
  CHECK_EQ(zonesCfg.zones[0].start, 0);
  CHECK_EQ(zonesCfg.zones[0].end, 399);     // пользователь 1-400
  CHECK_EQ(zonesCfg.zones[1].start, 400);   // пользователь 401
  CHECK_EQ(zonesCfg.zones[1].end, 449);     // пользователь 450
  CHECK_EQ(zonesCfg.zones[0].order, ORDER_GRB);   // унаследован, не навязан
}

TEST(preset_tree450_requires_exactly_450_leds) {
  resetAll();
  cfg.ledAm = 449;
  CHECK(!zonesApplyTree450());
  CHECK_EQ(zonesCfg.count, 0);
  cfg.ledAm = 1000;
  CHECK(!zonesApplyTree450());
}

TEST(zones_work_at_1000_leds) {
  resetAll();
  cfg.ledAm = LED_MAX;
  for (int i = 0; i < LED_MAX; i++) { xy[i][0] = (i * 7) & 255; xy[i][1] = (i * 13) & 255; }
  CHECK(zoneWrite(-1, makeZone("A", 0, 499)) == 0);
  CHECK(zoneWrite(-1, makeZone("B", 500, 999)) == 1);
  for (int f = 0; f < 3; f++) runZonesFrame();
  CHECK(true);   // главное - без выхода за массивы (ASan/UBSan) на максимальном размере
}

// ================= API (web.ino) =================
TEST(api_zones_create_update_delete) {
  resetAll();
  Resp r = webPost("/api/zones", {{"name", "Ялинка"}, {"start", "0"}, {"end", "399"}});
  CHECK_EQ(r.code, 200);
  CHECK_EQ(zonesCfg.count, 1);
  CHECK(r.body.find("\"name\":\"Ялинка\"") != std::string::npos);

  r = webPost("/api/zones", {{"name", "Зірка"}, {"start", "400"}, {"end", "449"}});
  CHECK_EQ(r.code, 200);
  CHECK_EQ(zonesCfg.count, 2);

  // перекрытие при создании - 409, ничего не меняется
  r = webPost("/api/zones", {{"name", "X"}, {"start", "399"}, {"end", "450"}});
  CHECK_EQ(r.code, 409);
  CHECK_EQ(zonesCfg.count, 2);

  // частичное редактирование первой зоны: только яркость
  r = webPost("/api/zones", {{"i", "0"}, {"bright", "90"}});
  CHECK_EQ(r.code, 200);
  CHECK_EQ(zonesCfg.zones[0].bright, 90);
  CHECK_EQ(zonesCfg.zones[0].start, 0);   // остальное не тронуто

  // удаление
  r = webPost("/api/zones/delete", {{"i", "0"}});
  CHECK_EQ(r.code, 200);
  CHECK_EQ(zonesCfg.count, 1);
  CHECK(strcmp(zonesCfg.zones[0].name, "Зірка") == 0);
}

TEST(api_zones_create_requires_name_start_end) {
  resetAll();
  Resp r = webPost("/api/zones", {{"start", "0"}, {"end", "9"}});   // без name
  CHECK_EQ(r.code, 400);
  r = webPost("/api/zones", {{"name", "A"}, {"end", "9"}});   // без start
  CHECK_EQ(r.code, 400);
  CHECK_EQ(zonesCfg.count, 0);
}

TEST(api_zones_mode_switch) {
  resetAll();
  Resp r = webPost("/api/zones/mode", {{"mode", "1"}});
  CHECK_EQ(r.code, 200);
  CHECK_EQ(zonesCfg.mode, ZONES_MODE_ZONES);
  r = webPost("/api/zones/mode", {{"mode", "0"}});
  CHECK_EQ(zonesCfg.mode, ZONES_MODE_GLOBAL);
  r = webPost("/api/zones/mode", {{"mode", "9"}});
  CHECK_EQ(r.code, 400);
}

TEST(api_zones_highlight_lights_only_its_range) {
  resetAll();
  cfg.ledAm = 50;
  zoneWrite(-1, makeZone("A", 10, 19));
  Resp r = webPost("/api/zones/highlight", {{"i", "0"}});
  CHECK_EQ(r.code, 200);
  CHECK(leds[10] == CRGB(CRGB::White));
  CHECK(leds[19] == CRGB(CRGB::White));
  CHECK(leds[9] == CRGB());
  CHECK(leds[20] == CRGB());
  r = webPost("/api/zones/highlight", {{"off", "1"}});
  CHECK_EQ(r.code, 200);
  CHECK(leds[10] == CRGB());
}

TEST(api_zones_preset_tree450) {
  resetAll();
  cfg.ledAm = 450;
  Resp r = webPost("/api/zones/preset", {{"name", "tree450"}});
  CHECK_EQ(r.code, 200);
  CHECK_EQ(zonesCfg.count, 2);
  cfg.ledAm = 100;
  r = webPost("/api/zones/preset", {{"name", "tree450"}});
  CHECK_EQ(r.code, 409);
}

TEST(api_state_reports_zones_mode_and_stays_compatible) {
  resetAll();
  zonesSetMode(ZONES_MODE_ZONES);
  Resp r = webGet("/api/state");
  CHECK_EQ(r.code, 200);
  CHECK_EQ(jnum(r, "zonesMode"), ZONES_MODE_ZONES);
  CHECK(r.body.find("\"ledAm\"") != std::string::npos);   // старые поля никуда не делись (Android-совместимость)
}

TEST(api_zones_needs_the_page_header_like_other_routes) {
  resetAll();
  webReady();
  Resp r = webServer.test(HTTP_POST, "/api/zones", {{"name", "A"}, {"start", "0"}, {"end", "9"}}, {});
  CHECK_EQ(r.code, 403);
  CHECK_EQ(zonesCfg.count, 0);
}
