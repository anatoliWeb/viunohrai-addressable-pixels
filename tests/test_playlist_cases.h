// Тесты Cycle 03: реєстр ефектів, нові ефекти (FX2_*), виправлення "мертвої зони" швидкості, playlist зони
// (режими INHERIT/SINGLE/SEQUENTIAL/RANDOM/SYNC/OFF), демонстраційні пресети, API, міграція старого формату зон.
// Подключается в конец test_firmware.cpp, после test_zones_cases.h (нужен makeZone) и test_web_cases.h (webPost/webGet).

// ================= реєстр ефектів =================
TEST(effect_registry_covers_every_id_with_sane_masks) {
  for (byte id = 0; id < EFFECT_COUNT; id++) {
    EffectDescriptor d = effectDescriptor(id);
    CHECK((d.paramsMask & PARAM_BRIGHTNESS) && (d.paramsMask & PARAM_SPEED));   // усі ефекти підтримують яскравість/швидкість
    // SCALE/TAIL/DENSITY - взаємовиключні семантики того самого поля scale, не більше однієї одразу
    int excl = !!(d.paramsMask & PARAM_SCALE) + !!(d.paramsMask & PARAM_TAIL) + !!(d.paramsMask & PARAM_DENSITY);
    CHECK(excl <= 1);
  }
  CHECK_EQ(effectDescriptor(0).category, EFF_CAT_GRADIENT);
  CHECK_EQ(effectDescriptor(ACTIVE_PALETTES).category, EFF_CAT_NOISE);
  CHECK_EQ(effectDescriptor(ACTIVE_PALETTES * 2 + FX_TWINKLE).category, EFF_CAT_SPARKLE);
  CHECK(effectDescriptor(ACTIVE_PALETTES * 2 + FX_FIRE).paramsMask & PARAM_DIRECTION);
  CHECK(!(effectDescriptor(ACTIVE_PALETTES * 2 + FX_FIRE).paramsMask & PARAM_PALETTE));   // огонь не использует палитру
  CHECK(effectDescriptor(EXT2_BASE + FX2_PULSE).category == EFF_CAT_BREATH);
  CHECK(!(effectDescriptor(EXT2_BASE + FX2_PULSE).paramsMask & PARAM_DIRECTION));   // пульс завжди вперед (Pixel Lab)
  CHECK(effectDescriptor(EXT2_BASE + FX2_COMET_DOWN).paramsMask & PARAM_TAIL);
  CHECK(EFFECT_COUNT == METEOR_EFF + 1);
}

// за межами (мусор) - не падає, повертає перший рядок реєстру
TEST(effect_registry_out_of_range_id_is_safe) {
  EffectDescriptor d = effectDescriptor(255);
  CHECK_EQ(d.category, EFF_CAT_GRADIENT);
}

// ================= виправлення "мертвої зони" швидкості (аудит розділу 5) =================
TEST(speed_dead_zone_119_to_137_is_fixed_except_the_documented_stop_at_128) {
  resetAll();
  lineUp(50);
  curEff = 1;   // обычный градиентный эффект, countP значим
  for (int sp = 100; sp <= 160; sp++) {
    effs[1].speed = sp;
    globalRt.countP = 0;
    uint16_t before = globalRt.countP;
    runEffect(1);
    uint16_t after = globalRt.countP;
    if (sp == 128) CHECK_EQ(after, before);          // документированный стоп - ровно 0
    else CHECK(after != before);                      // любое другое значение - видимое движение, без замирания
  }
}

TEST(gradient_and_noise_without_calibration_vary_along_the_strip) {
  resetAll();
  cfg.ledAm = 200;
  recalcBounds();
  runEffect(0);
  for (int f = 0; f < 30; f++) runEffect(0);
  bool varies = false;
  for (int i = 1; i < 200; i++) varies |= !(leds[i] == leds[0]);
  CHECK(varies);
}

TEST(meteor_paints_from_the_end_of_the_strip_towards_the_start) {
  resetAll();
  cfg.ledAm = 100;
  recalcBounds();
  meteorFx.speed = 255;
  for (int f = 0; f < 20; f++) runEffect(METEOR_EFF);
  CHECK(sumRgb(70, 100) > 0);
  CHECK(!(leds[99] == leds[0]));
}

// ================= нові ефекти FX2_* (Cycle 03) =================
static const int EXT2_0 = EXT2_BASE;

TEST(fx2_effects_render_inside_the_strip_and_stay_alive) {
  resetAll();
  lineUp(100);
  leds[100] = CRGB(9, 8, 7);
  for (int e = 0; e < EXT_EFFECTS2; e++) {
    for (auto& l : leds) l = CRGB();
    leds[100] = CRGB(9, 8, 7);
    for (int f = 0; f < 60; f++) runEffect(EXT2_0 + e);
    CHECK(leds[100] == CRGB(9, 8, 7));   // ничего за пределами ledAm
    CHECK(sumRgb(0, 100) > 0);           // эффект что-то показывает
  }
}

TEST(fx2_effects_survive_zero_size_map_and_extreme_settings) {
  resetAll();
  cfg.ledAm = LED_MAX;
  for (int i = 0; i < LED_MAX; i++) xy[i][0] = xy[i][1] = 77;
  recalcBounds();
  const int settings[][2] = {{0, 0}, {255, 255}, {0, 255}, {255, 0}, {128, 128}};
  for (int e = 0; e < EXT_EFFECTS2; e++) {
    for (auto& s : settings) {
      effsX2[e].scale = s[0];
      effsX2[e].speed = s[1];
      for (int f = 0; f < 5; f++) runEffect(EXT2_0 + e);
    }
  }
  CHECK(true);   // без выхода за массивы/деления на ноль (ASan/UBSan)
}

TEST(fx2_pulse_is_a_triangle_wave_of_brightness_over_time) {
  resetAll();
  lineUp(10);
  effsX2[FX2_PULSE].speed = 190;
  int seenBright = 0, seenDark = 0;
  for (int f = 0; f < 200; f++) {
    runEffect(EXT2_0 + FX2_PULSE);
    int s = sumRgb(0, 10);
    if (s > 10 * 150) seenBright = 1;
    if (s < 10 * 40) seenDark = 1;
  }
  CHECK(seenBright && seenDark);   // яскравість реально ходить вгору-вниз, не застигла
}

TEST(fx2_pulse_uses_direct_speed_not_centered_at_128) {
  // Pixel Lab: формула пряма (0..255), не "128 - стоп" - навіть низька швидкість (не 0) має рухатись
  resetAll();
  lineUp(10);
  effsX2[FX2_PULSE].speed = 50;
  uint32_t before = zoneRt[0].linPhase;   // не используется в Global, но проверим через globalRt
  (void)before;
  uint32_t p0 = globalRt.linPhase;
  runEffect(EXT2_0 + FX2_PULSE);
  CHECK(globalRt.linPhase != p0);
  CHECK_EQ((uint32_t)(globalRt.linPhase - p0), (uint32_t)50);
}

TEST(comet_repaints_the_strip_with_the_chosen_colors) {
  resetAll();
  cfg.ledAm = 100;
  recalcBounds();
  for (byte up = 0; up < 2; up++) {
    MeteorCfg& m = meteorCfg[up];
    m.interval = 1;
    m.count = 2;
    m.col[0][0] = m.col[1][1] = 255;
    byte id = EXT2_BASE + (up ? FX2_COMET_UP : FX2_COMET_DOWN);
    effAt(id).speed = 255;
    bool sawRed = false, sawGreen = false;
    for (int f = 0; f < 100; f++) {
      runEffect(id);
      sawRed |= leds[50].r > 0 && leds[50].g == 0;
      sawGreen |= leds[50].g > 0 && leds[50].r == 0;
    }
    CHECK(sawRed && sawGreen);
  }
}

TEST(comet_interval_and_colors_are_set_over_the_api) {
  resetAll();
  Resp r = webPost("/api/effect", {{"n", "30"}, {"interval", "5"}, {"colors", "ff000000FF10"}});
  CHECK_EQ(r.code, 200);
  CHECK_EQ(meteorCfg[0].interval, (byte)5);
  CHECK_EQ(meteorCfg[0].count, (byte)2);
  CHECK_EQ(meteorCfg[0].col[1][1], (byte)255);
  CHECK_EQ(meteorCfg[0].col[1][2], (byte)16);
  CHECK_EQ(webPost("/api/effect", {{"n", "30"}, {"colors", ""}}).code, 200);
  CHECK_EQ(meteorCfg[0].count, (byte)0);
  CHECK_EQ(webPost("/api/effect", {{"n", "30"}, {"colors", "ff00"}}).code, 400);
  CHECK_EQ(webPost("/api/effect", {{"n", "31"}, {"interval", "21"}}).code, 400);
  CHECK_EQ(webPost("/api/effect", {{"n", "0"}, {"interval", "2"}}).code, 400);
}

TEST(fx2_comets2_two_comets_meet_without_crashing) {
  resetAll();
  lineUp(150);
  for (int f = 0; f < 30; f++) runEffect(EXT2_0 + FX2_COMET_UP);
  CHECK(sumRgb(0, 150) > 0);
}

// ================= playlist: режими =================
static int rgbLitCount(int a, int b) {
  int n = 0;
  for (int i = a; i < b; i++) n += (leds[i].r || leds[i].g || leds[i].b);
  return n;
}

TEST(playlist_single_mode_with_empty_list_behaves_like_cycle02_zone) {
  resetAll();
  cfg.ledAm = 100;
  for (int i = 0; i < 100; i++) { xy[i][0] = i; xy[i][1] = i; }
  Zone z = makeZone("A", 0, 99);
  z.effect = ACTIVE_PALETTES * 2 + FX_FIRE;
  z.speed = 180;
  CHECK_EQ(z.pl.mode, (byte)PL_MODE_SINGLE);
  CHECK_EQ(z.pl.count, 0);
  zoneWrite(-1, z);
  for (int f = 0; f < 10; f++) runZonesFrame();
  CHECK(sumRgb(0, 100) > 0);
  CHECK_EQ(zonePlaylistActiveEffect(0), (byte)(ACTIVE_PALETTES * 2 + FX_FIRE));
}

TEST(playlist_sequential_cycles_through_the_list_by_duration) {
  resetAll();
  cfg.ledAm = 50;
  for (int i = 0; i < 50; i++) { xy[i][0] = i; xy[i][1] = i; }
  Zone z = makeZone("Seq", 0, 49);
  zoneWrite(-1, z);
  PlaylistSlot s0, s1;
  s0.effectId = 0; s0.durationS = 1;
  s1.effectId = ACTIVE_PALETTES * 2 + FX_WAVE_Y; s1.durationS = 1;
  PlaylistSlot slots[2] = {s0, s1};
  CHECK(zonePlaylistSetSlots(0, slots, 2));
  CHECK(zonePlaylistSetMode(0, PL_MODE_SEQUENTIAL, 0));
  CHECK_EQ(zonePlaylistActiveEffect(0), (byte)0);
  zonesCfg.mode = ZONES_MODE_ZONES;
  fakeMillis() += 40;
  effects();   // первый кадр после смены режима лишь стартует таймер шага (plStepStartMs == 0)
  CHECK_EQ(zoneRt[0].plIdx, (byte)0);
  fakeMillis() += 1100;   // прошло больше durationS=1с - следующий кадр должен переключить шаг
  effects();
  CHECK_EQ(zoneRt[0].plIdx, (byte)1);
  CHECK_EQ(zonePlaylistActiveEffect(0), (byte)(ACTIVE_PALETTES * 2 + FX_WAVE_Y));
  fakeMillis() += 1100;
  effects();
  CHECK_EQ(zoneRt[0].plIdx, (byte)0);   // по колу назад к первому
}

TEST(playlist_random_does_not_repeat_the_same_index_twice_in_a_row) {
  resetAll();
  cfg.ledAm = 50;
  for (int i = 0; i < 50; i++) { xy[i][0] = i; xy[i][1] = i; }
  zoneWrite(-1, makeZone("Rnd", 0, 49));
  PlaylistSlot slots[3];
  for (int i = 0; i < 3; i++) { slots[i] = PlaylistSlot(); slots[i].effectId = i; slots[i].durationS = 1; }
  zonePlaylistSetSlots(0, slots, 3);
  zonePlaylistSetMode(0, PL_MODE_RANDOM, 0);
  zonesCfg.mode = ZONES_MODE_ZONES;
  fakeMillis() += 40;
  effects();
  byte prev = zoneRt[0].plIdx;
  for (int step = 0; step < 50; step++) {
    fakeMillis() += 1100;
    effects();
    CHECK(zoneRt[0].plIdx != prev);   // ніколи не повторює той самий індекс двічі поспіль
    prev = zoneRt[0].plIdx;
  }
}

TEST(playlist_off_mode_is_dark_even_with_a_configured_list) {
  resetAll();
  cfg.ledAm = 50;
  for (auto& l : leds) l = CRGB(5, 5, 5);
  for (int i = 0; i < 50; i++) { xy[i][0] = i; xy[i][1] = i; }
  zoneWrite(-1, makeZone("Off", 0, 49));
  PlaylistSlot s; s.effectId = 0; s.durationS = 0;
  PlaylistSlot slots[1] = {s};
  zonePlaylistSetSlots(0, slots, 1);
  zonePlaylistSetMode(0, PL_MODE_OFF, 0);
  runZonesFrame();
  CHECK_EQ(sumRgb(0, 50), 0);
}

TEST(playlist_inherit_copies_target_zone_fully) {
  resetAll();
  cfg.ledAm = 100;
  for (int i = 0; i < 100; i++) { xy[i][0] = i; xy[i][1] = i; }
  Zone body = makeZone("Body", 0, 49);
  body.effect = ACTIVE_PALETTES * 2 + FX_FIRE;
  body.speed = 200;
  zoneWrite(-1, body);
  Zone star = makeZone("Star", 50, 99);
  zoneWrite(-1, star);
  zonePlaylistSetMode(1, PL_MODE_INHERIT, 0);   // star inherits body (zone index 0)
  for (int f = 0; f < 5; f++) runZonesFrame();
  CHECK_EQ(zonePlaylistActiveEffect(1), (byte)(ACTIVE_PALETTES * 2 + FX_FIRE));
}

TEST(playlist_inherit_falls_back_to_own_params_when_target_invalid) {
  resetAll();
  cfg.ledAm = 50;
  for (int i = 0; i < 50; i++) { xy[i][0] = i; xy[i][1] = i; }
  Zone z = makeZone("Lonely", 0, 49);
  z.effect = 3;
  zoneWrite(-1, z);
  zonePlaylistSetMode(0, PL_MODE_INHERIT, 5);   // ref на неіснуючу зону
  CHECK_EQ(zonePlaylistActiveEffect(0), (byte)3);   // впало на власний z.effect, не впало і не завмерло
  for (int f = 0; f < 3; f++) runZonesFrame();
  CHECK(true);   // головне - без падіння
}

// Виправлення QA-аудиту: SYNC без дійсного кроку в цілі (ціль SINGLE/OFF/INHERIT чи недійсна) йде за власним
// розкладом, як SEQUENTIAL, а не зупиняється/лишається порожньою.
TEST(playlist_sync_runs_its_own_schedule_when_target_has_no_step) {
  resetAll();
  cfg.ledAm = 100;
  for (int i = 0; i < 100; i++) { xy[i][0] = i; xy[i][1] = i; }
  Zone body = makeZone("Body", 0, 49);   // SINGLE (без playlist) - не веде власний крок
  zoneWrite(-1, body);
  Zone star = makeZone("Star", 50, 99);
  zoneWrite(-1, star);
  PlaylistSlot slots[2];
  slots[0].effectId = 0; slots[0].durationS = 1;
  slots[1].effectId = ACTIVE_PALETTES * 2 + FX_WAVE_R; slots[1].durationS = 1;
  zonePlaylistSetSlots(1, slots, 2);
  zonePlaylistSetMode(1, PL_MODE_SYNC, 0);
  fakeMillis() += 40;
  runZonesFrame();
  CHECK_EQ(zoneRt[1].plIdx, (byte)0);
  fakeMillis() += 1100;
  runZonesFrame();
  CHECK_EQ(zoneRt[1].plIdx, (byte)1);   // перемкнулось само, попри те що "основна" зона нічого не транслює
}

TEST(playlist_sync_follows_target_step_when_target_has_one) {
  resetAll();
  cfg.ledAm = 100;
  for (int i = 0; i < 100; i++) { xy[i][0] = i; xy[i][1] = i; }
  Zone body = makeZone("Body", 0, 49);
  zoneWrite(-1, body);
  PlaylistSlot bodySlots[2];
  bodySlots[0].effectId = 0; bodySlots[0].durationS = 1;
  bodySlots[1].effectId = 1; bodySlots[1].durationS = 1;
  zonePlaylistSetSlots(0, bodySlots, 2);
  zonePlaylistSetMode(0, PL_MODE_SEQUENTIAL, 0);

  Zone star = makeZone("Star", 50, 99);
  zoneWrite(-1, star);
  PlaylistSlot starSlots[2];
  starSlots[0].effectId = ACTIVE_PALETTES * 2 + FX_WAVE_Y; starSlots[0].durationS = 1;
  starSlots[1].effectId = ACTIVE_PALETTES * 2 + FX_WAVE_R; starSlots[1].durationS = 1;
  zonePlaylistSetSlots(1, starSlots, 2);
  zonePlaylistSetMode(1, PL_MODE_SYNC, 0);

  fakeMillis() += 40;
  runZonesFrame();
  CHECK_EQ(zoneRt[0].plIdx, (byte)0);
  fakeMillis() += 1100;
  runZonesFrame();   // шаг основной зоны переключился - звезда должна пойти в ногу
  CHECK_EQ(zoneRt[0].plIdx, (byte)1);
  CHECK_EQ(zonePlaylistActiveEffect(1), (byte)starSlots[1].effectId);
}

// ================= перевизначення параметрів на рівні слота =================
TEST(playlist_slot_override_applies_only_during_its_own_step) {
  resetAll();
  cfg.ledAm = 50;
  for (int i = 0; i < 50; i++) { xy[i][0] = i; xy[i][1] = i; }
  Zone z = makeZone("Ov", 0, 49);
  z.bright = 255;
  zoneWrite(-1, z);
  PlaylistSlot s0, s1;
  s0.effectId = 0; s0.durationS = 1; s0.ovFlags = OV_BRIGHT; s0.ovBright = 10;
  s1.effectId = 0; s1.durationS = 1;   // без перевизначення - знову параметри зони
  PlaylistSlot slots[2] = {s0, s1};
  zonePlaylistSetSlots(0, slots, 2);
  zonePlaylistSetMode(0, PL_MODE_SEQUENTIAL, 0);
  fakeMillis() += 40;
  runZonesFrame();
  int dim = sumRgb(0, 50);
  fakeMillis() += 1100;
  runZonesFrame();
  int normal = sumRgb(0, 50);
  CHECK(normal > dim);   // крок без перевизначення яскравіший - дефолт зони (255) повернувся
}

// ================= ручний перехід, копіювання, пресети =================
TEST(playlist_manual_next_switches_immediately) {
  resetAll();
  cfg.ledAm = 50;
  for (int i = 0; i < 50; i++) { xy[i][0] = i; xy[i][1] = i; }
  zoneWrite(-1, makeZone("Z", 0, 49));
  PlaylistSlot slots[2];
  slots[0].effectId = 0; slots[0].durationS = 0;   // нескінченно - без ручного переходу не переключилось б
  slots[1].effectId = 1; slots[1].durationS = 0;
  zonePlaylistSetSlots(0, slots, 2);
  zonePlaylistSetMode(0, PL_MODE_SEQUENTIAL, 0);
  CHECK_EQ(zoneRt[0].plIdx, (byte)0);
  CHECK(zonePlaylistNext(0));
  CHECK_EQ(zoneRt[0].plIdx, (byte)1);
}

TEST(playlist_copy_duplicates_the_whole_list_independently) {
  resetAll();
  cfg.ledAm = 100;
  for (int i = 0; i < 100; i++) { xy[i][0] = i; xy[i][1] = i; }
  zoneWrite(-1, makeZone("A", 0, 49));
  zoneWrite(-1, makeZone("B", 50, 99));
  PlaylistSlot slots[1];
  slots[0].effectId = 7; slots[0].durationS = 5;
  zonePlaylistSetSlots(0, slots, 1);
  zonePlaylistSetMode(0, PL_MODE_SEQUENTIAL, 0);
  CHECK(zonePlaylistCopy(0, 1));
  CHECK_EQ(zonesCfg.zones[1].pl.count, (byte)1);
  CHECK_EQ(zonesCfg.zones[1].pl.slots[0].effectId, (byte)7);
  // независимое редактирование - правка одной зоны не должна задевать другую
  PlaylistSlot s2[1];
  s2[0].effectId = 9; s2[0].durationS = 5;
  zonePlaylistSetSlots(1, s2, 1);
  CHECK_EQ(zonesCfg.zones[0].pl.slots[0].effectId, (byte)7);
}

TEST(demo_presets_apply_and_stay_editable_afterwards) {
  resetAll();
  cfg.ledAm = 50;
  for (int i = 0; i < 50; i++) { xy[i][0] = i; xy[i][1] = i; }
  zoneWrite(-1, makeZone("Z", 0, 49));
  CHECK(zonePlaylistApplyPreset(0, 0));   // "Універсальний"
  CHECK(zonesCfg.zones[0].pl.count > 0);
  byte before = zonesCfg.zones[0].pl.slots[0].effectId;
  PlaylistSlot edited[1];
  edited[0].effectId = before + 1 < EFFECT_COUNT ? before + 1 : 0;
  edited[0].durationS = 1;
  CHECK(zonePlaylistSetSlots(0, edited, 1));
  CHECK_EQ(zonesCfg.zones[0].pl.count, (byte)1);   // пресет редагується, не є посиланням
  for (byte p = 0; p < DEMO_PRESET_COUNT; p++) CHECK(zonePlaylistApplyPreset(0, p));   // усі 7 застосовні без падіння
}

// ================= API (web.ino) =================
TEST(api_playlist_mode_slots_and_active_effect) {
  resetAll();
  cfg.ledAm = 50;
  for (int i = 0; i < 50; i++) { xy[i][0] = i; xy[i][1] = i; }
  zoneWrite(-1, makeZone("Z", 0, 49));
  Resp r = webPost("/api/zones/playlist/slot", {{"i", "0"}, {"k", "0"}, {"eff", "0"}, {"dur", "5"}});
  CHECK_EQ(r.code, 200);
  CHECK_EQ(zonesCfg.zones[0].pl.count, (byte)1);
  r = webPost("/api/zones/playlist/slot", {{"i", "0"}, {"k", "1"}, {"eff", "1"}, {"dur", "5"}});
  CHECK_EQ(r.code, 200);
  CHECK_EQ(zonesCfg.zones[0].pl.count, (byte)2);
  r = webPost("/api/zones/playlist/mode", {{"i", "0"}, {"mode", "2"}});   // SEQUENTIAL
  CHECK_EQ(r.code, 200);
  r = webGet("/api/zones/playlist", {{"i", "0"}});
  CHECK_EQ(r.code, 200);
  CHECK(r.body.find("\"count\":2") != std::string::npos);
  r = webPost("/api/zones/playlist/slot/delete", {{"i", "0"}, {"k", "0"}});
  CHECK_EQ(r.code, 200);
  CHECK_EQ(zonesCfg.zones[0].pl.count, (byte)1);
  CHECK_EQ(zonesCfg.zones[0].pl.slots[0].effectId, (byte)1);
}

TEST(api_playlist_rejects_bad_zone_or_mode) {
  resetAll();
  Resp r = webGet("/api/zones/playlist", {{"i", "0"}});
  CHECK_EQ(r.code, 404);   // зоны ещё нет
  cfg.ledAm = 50;
  zoneWrite(-1, makeZone("Z", 0, 49));
  r = webPost("/api/zones/playlist/mode", {{"i", "0"}, {"mode", "99"}});
  CHECK_EQ(r.code, 400);
}

TEST(api_playlist_presets_list_and_apply) {
  resetAll();
  cfg.ledAm = 50;
  zoneWrite(-1, makeZone("Z", 0, 49));
  Resp r = webGet("/api/zones/playlist/presets");
  CHECK_EQ(r.code, 200);
  CHECK(r.body.find("Універсальний") != std::string::npos);
  r = webPost("/api/zones/playlist/preset", {{"i", "0"}, {"preset", "4"}});   // "Зірка"
  CHECK_EQ(r.code, 200);
  CHECK(zonesCfg.zones[0].pl.count > 0);
}

TEST(api_playlist_copy_and_next) {
  resetAll();
  cfg.ledAm = 100;
  zoneWrite(-1, makeZone("A", 0, 49));
  zoneWrite(-1, makeZone("B", 50, 99));
  webPost("/api/zones/playlist/slot", {{"i", "0"}, {"k", "0"}, {"eff", "3"}, {"dur", "5"}});
  webPost("/api/zones/playlist/mode", {{"i", "0"}, {"mode", "2"}});
  Resp r = webPost("/api/zones/playlist/copy", {{"from", "0"}, {"to", "1"}});
  CHECK_EQ(r.code, 200);
  CHECK_EQ(zonesCfg.zones[1].pl.slots[0].effectId, (byte)3);
  r = webPost("/api/zones/playlist/slot", {{"i", "0"}, {"k", "1"}, {"eff", "4"}, {"dur", "5"}});
  CHECK_EQ(r.code, 200);
  r = webPost("/api/zones/playlist/next", {{"i", "0"}});
  CHECK_EQ(r.code, 200);
  CHECK_EQ(zoneRt[0].plIdx, (byte)1);
}

TEST(api_zones_list_reports_playlist_summary) {
  resetAll();
  cfg.ledAm = 50;
  zoneWrite(-1, makeZone("Z", 0, 49));
  Resp r = webGet("/api/zones");
  CHECK_EQ(r.code, 200);
  CHECK(r.body.find("\"plMode\"") != std::string::npos);
  CHECK(r.body.find("\"plActive\"") != std::string::npos);
}

// ================= міграція Cycle 02 → Cycle 03 (симуляція перезавантаження) =================
TEST(legacy_zones_format_migrates_without_losing_settings) {
  resetAll();
  // имитируем старый (Cycle 02) блок EEPROM вручную - структура той же формы, что и ZoneLegacyV2/ZonesCfgLegacyV2
  struct OldZone {
    char name[ZONE_NAME_LEN + 1] = "";
    uint16_t start = 0, end = 0;
    byte effect = 0, bright = 255, speed = 150, scale = 50, order = ORDER_GRB, flags = ZONE_FLAG_ENABLED;
    byte colR = 255, colG = 255, colB = 255;
  };
  struct OldZonesCfg {
    byte mode = ZONES_MODE_GLOBAL;
    byte count = 0;
    OldZone zones[MAX_ZONES];
  };
  OldZonesCfg old;
  old.mode = ZONES_MODE_ZONES;
  old.count = 1;
  strncpy(old.zones[0].name, "Ялинка", ZONE_NAME_LEN);
  old.zones[0].start = 0;
  old.zones[0].end = 399;
  old.zones[0].effect = 3;
  old.zones[0].bright = 120;
  old.zones[0].speed = 170;
  old.zones[0].scale = 40;

  uint16_t addr = 100;   // произвольный адрес блока в тестовой «EEPROM»
  EEPROM.begin(4096);
  const uint8_t* p = (const uint8_t*)&old;
  for (uint16_t i = 0; i < sizeof(OldZonesCfg); i++) EEPROM.write(addr + i, p[i]);
  EEPROM.write(addr + sizeof(OldZonesCfg), 'a');   // старый ключ Cycle 02

  CHECK(zonesMigrateLegacyV2(addr));
  CHECK_EQ(zonesCfg.mode, ZONES_MODE_ZONES);
  CHECK_EQ(zonesCfg.count, 1);
  CHECK(strcmp(zonesCfg.zones[0].name, "Ялинка") == 0);
  CHECK_EQ(zonesCfg.zones[0].effect, (byte)3);
  CHECK_EQ(zonesCfg.zones[0].bright, (byte)120);
  CHECK_EQ(zonesCfg.zones[0].speed, (byte)170);
  CHECK_EQ(zonesCfg.zones[0].scale, (byte)40);
  CHECK_EQ(zonesCfg.zones[0].pl.mode, (byte)PL_MODE_SINGLE);
  CHECK_EQ(zonesCfg.zones[0].pl.count, (byte)0);   // старая зона рендерится через z.effect напрямую, без слотов
  CHECK_EQ(zonePlaylistActiveEffect(0), (byte)3);

  // повторный вызов (как было бы на следующей загрузке, уже в новом формате) ничего не трогает повторно
  EEPROM.write(addr + sizeof(ZonesCfg), ZONES_KEY);
  CHECK(!zonesMigrateLegacyV2(addr));
}

TEST(fresh_install_without_legacy_block_does_not_migrate) {
  resetAll();
  EEPROM.begin(4096);   // чистая (стёртая, 0xFF) память - ни старого, ни нового ключа нет
  CHECK(!zonesMigrateLegacyV2(200));
  CHECK_EQ(zonesCfg.count, 0);
}

// ================= масштаб: 1/10/450/1000 LED, MAX_ZONES зон, "Ялинка 450" =================
TEST(playlist_works_at_extreme_led_counts) {
  for (int n : {1, 10, 450, 1000}) {
    resetAll();
    cfg.ledAm = n;
    for (int i = 0; i < n; i++) { xy[i][0] = (i * 7) & 255; xy[i][1] = (i * 13) & 255; }
    recalcBounds();
    int end = n - 1;
    CHECK(zoneWrite(-1, makeZone("Z", 0, end)) == 0);
    PlaylistSlot slots[2];
    slots[0].effectId = 0; slots[0].durationS = 1;
    slots[1].effectId = ACTIVE_PALETTES * 2 + FX_CHASE; slots[1].durationS = 1;
    CHECK(zonePlaylistSetSlots(0, slots, 2));
    CHECK(zonePlaylistSetMode(0, PL_MODE_SEQUENTIAL, 0));
    for (int f = 0; f < 3; f++) runZonesFrame();
    CHECK(true);   // без выхода за массивы на граничных размерах (ASan/UBSan)
  }
}

TEST(playlist_works_with_the_maximum_number_of_zones) {
  resetAll();
  cfg.ledAm = LED_MAX;
  for (int i = 0; i < LED_MAX; i++) { xy[i][0] = (i * 7) & 255; xy[i][1] = (i * 13) & 255; }
  recalcBounds();
  int step = LED_MAX / MAX_ZONES;
  for (int i = 0; i < MAX_ZONES; i++) {
    CHECK(zoneWrite(-1, makeZone("Z", i * step, (i + 1) * step - 1)) == i);
    PlaylistSlot slots[2];
    slots[0].effectId = i % EFFECT_COUNT; slots[0].durationS = 1;
    slots[1].effectId = (i + 1) % EFFECT_COUNT; slots[1].durationS = 1;
    zonePlaylistSetSlots(i, slots, 2);
    zonePlaylistSetMode(i, (i % 2) ? PL_MODE_RANDOM : PL_MODE_SEQUENTIAL, 0);
  }
  CHECK_EQ(zonesCfg.count, MAX_ZONES);
  for (int f = 0; f < 5; f++) runZonesFrame();
  CHECK(true);
}

// сценарій власника: «Ялинка 450» (1-400 основне тіло зі своїм набором, 401-450 зірка в SYNC), перевірка
// незалежного й синхронізованого перемикання, і «перезавантаження» (нові Runtime-об'єкти з тими самими EEPROM-даними).
TEST(tree450_scenario_independent_and_synced_switching_survives_reboot) {
  resetAll();
  cfg.ledAm = 450;
  for (int i = 0; i < 450; i++) { xy[i][0] = (i * 7) & 255; xy[i][1] = (i * 13) & 255; }
  recalcBounds();
  CHECK(zonesApplyTree450());   // зона 0: 0-399 "Ялинка", зона 1: 400-449 "Зірка"
  PlaylistSlot body[2];
  body[0].effectId = 0; body[0].durationS = 1;
  body[1].effectId = ACTIVE_PALETTES * 2 + FX_WAVE_Y; body[1].durationS = 1;
  zonePlaylistSetSlots(0, body, 2);
  zonePlaylistSetMode(0, PL_MODE_SEQUENTIAL, 0);

  PlaylistSlot star[2];
  star[0].effectId = ACTIVE_PALETTES * 2 + FX_TWINKLE; star[0].durationS = 1;
  star[1].effectId = EXT2_BASE + FX2_PULSE; star[1].durationS = 1;
  zonePlaylistSetSlots(1, star, 2);
  zonePlaylistSetMode(1, PL_MODE_SYNC, 0);   // refZone=0 (Ялинка)

  fakeMillis() += 40;
  runZonesFrame();
  CHECK_EQ(zoneRt[0].plIdx, (byte)0);
  // SYNC бере крок цілі напряму (idx рахується на льоту з zoneRt[0].plIdx, не копіюється у зоні власний
  // zoneRt[1].plIdx), тож перевіряємо саме активний ефект, а не рантайм-поле.
  CHECK_EQ(zonePlaylistActiveEffect(1), star[0].effectId);
  fakeMillis() += 1100;
  runZonesFrame();
  CHECK_EQ(zoneRt[0].plIdx, (byte)1);
  CHECK_EQ(zonePlaylistActiveEffect(1), star[1].effectId);   // переключились вместе

  // «перезавантаження»: EEPROM-конфигурация (zonesCfg) цела, рантайм (zoneRt) обнуляется - так и задумано
  zoneRt[0] = ZoneRuntime();
  zoneRt[1] = ZoneRuntime();
  CHECK_EQ(zonesCfg.zones[0].pl.count, (byte)2);   // конфигурация playlist пережила "перезагрузку"
  CHECK_EQ(zonesCfg.zones[1].pl.mode, (byte)PL_MODE_SYNC);
  fakeMillis() += 40;
  runZonesFrame();
  CHECK_EQ(zoneRt[0].plIdx, (byte)0);   // плеер снова стартует с шага 0 (задокументированное поведение)
  CHECK_EQ(zoneRt[1].plIdx, (byte)0);
}
