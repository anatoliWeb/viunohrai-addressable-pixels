// Тести на дефекти, знайдені браузерними тестами проти справжнього web.ino (кожен тест падає БЕЗ відповідного
// виправлення firmware; перевірено вручну перед комітом цих виправлень). Підключається в кінці test_firmware.cpp,
// після test_segments_cases.h (makeZone, setupStrip, webPost/webGet).

// ================= 1. handlePlaylistPresetsGet: item[64] замалий для кирилічних назв пресетів =================
TEST(bug1_playlist_presets_json_is_not_truncated) {
  resetAll();
  Resp r = webGet("/api/zones/playlist/presets");
  CHECK_EQ(r.code, 200);
  CHECK(r.body.find("\"Кольорові хвилі\"") != std::string::npos);
  CHECK(r.body.find("\"Вогонь та тепло\"") != std::string::npos);
  // головна перевірка: старий item[64] обривав snprintf рядок ПОСЕРЕДИНІ об'єкта (напр. `"count":,{...`) -
  // фігурні дужки лишались незбалансованими, хоча останній символ відповіді все одно "}" (додається окремо,
  // в кінці) і кількість "\"i\":" не змінювалась - обидві ці перевірки НЕ ловили баг, доведено емпірично.
  int open = 0, close = 0;
  for (char c : r.body) { if (c == '{') open++; else if (c == '}') close++; }
  CHECK_EQ(open, close);
  CHECK_EQ(open, (int)DEMO_PRESET_COUNT + 1);   // +1 - зовнішній об'єкт {"presets":[...]}
  // кожен об'єкт пресету мусить закінчуватись коректно - перевіряємо найдовшу назву до кінця об'єкта включно
  CHECK(r.body.find("\"Кольорові хвилі\",\"mode\":") != std::string::npos);
}

// ================= 2. ledsShow ігнорує майстер без жодної фізичної ділянки =================
TEST(bug2_wizard_bypass_works_even_without_any_physical_segment) {
  resetAll();
  setupStrip(50);
  colorOrder.order = ORDER_GRB;   // глобальний порядок, відмінний від RGB
  CHECK_EQ(segsCfg.count, (byte)0);   // жодної ділянки
  CHECK(wizStart(0, 9, "X"));
  wizRenderChannel();   // канал 0 - канонічний червоний, в обхід мапінгу
  ledsShow(100);
  CHECK(stripObj.sent[0] == CRGB(255, 0, 0));   // не підмінений глобальним GRB
}

TEST(bug2_wizard_confirm_override_works_even_without_any_physical_segment) {
  resetAll();
  setupStrip(50);
  colorOrder.order = 5;   // BGR (ORDER_PERM[5]={2,1,0}) - лише ORDER_RGB/ORDER_GRB мають named-макроси
  wizStart(0, 9, "X");
  wizAnswer(WIZ_ANS_RED);
  wizAnswer(WIZ_ANS_GREEN);
  wizAnswer(WIZ_ANS_BLUE);   // RGB -> proposedOrder == ORDER_RGB
  CHECK_EQ(wiz.step, (byte)WIZ_STEP_CONFIRM);
  ledTestRender();
  ledsShow(100);
  CHECK(stripObj.sent[0] == CRGB::Red);   // контрольний тест показує канонічний червоний, не BGR
}

// ================= 3. майстер не міг переписати наявну ділянку і не перевіряв перетини на старті =================
TEST(bug3_wizard_can_recalibrate_an_existing_segment_in_place) {
  resetAll();
  setupStrip(50);
  PhysicalSegment s; s.startLed = 0; s.endLed = 9; s.order = ORDER_GRB;
  CHECK(segWrite(-1, s) == 0);
  CHECK(wizStart(0, 9, "Повтор"));   // той самий діапазон - не перетин, це перекалібровка
  wizAnswer(WIZ_ANS_RED);
  wizAnswer(WIZ_ANS_GREEN);
  wizAnswer(WIZ_ANS_BLUE);
  CHECK_EQ(wiz.step, (byte)WIZ_STEP_CONFIRM);
  CHECK(wizConfirm(true));
  CHECK_EQ(segsCfg.count, (byte)1);   // відредагована та сама ділянка, не нова
  CHECK_EQ(segsCfg.segments[0].order, (byte)ORDER_RGB);
}

TEST(bug3_wizard_start_rejects_overlap_with_a_different_segment) {
  resetAll();
  PhysicalSegment s; s.startLed = 0; s.endLed = 19;
  segWrite(-1, s);
  CHECK(!wizStart(10, 29, "X"));   // перетинає ділянку 0-19, не точний збіг
  CHECK_EQ(wiz.step, (byte)WIZ_STEP_IDLE);
}

// ================= 4. крок каналу майстра без тайм-ауту; тайм-аут confirm лишає оверрайд увімкненим =================
TEST(bug4_wizard_channel_step_times_out) {
  resetAll();
  CHECK(wizStart(0, 9, "X"));
  fakeMillis() += 121000;   // > WIZ_TIMEOUT_MS
  wizCheckTimeout();
  CHECK_EQ(wiz.step, (byte)WIZ_STEP_IDLE);
  CHECK_EQ(wizBypassA, -1);
  CHECK_EQ(wizBypassB, -1);
}

TEST(bug4_wizard_confirm_override_is_cleared_when_underlying_ledtest_times_out) {
  resetAll();
  setupStrip(10);
  wizStart(0, 9, "X");
  wizAnswer(WIZ_ANS_RED);
  wizAnswer(WIZ_ANS_GREEN);
  wizAnswer(WIZ_ANS_BLUE);
  CHECK_EQ(wiz.step, (byte)WIZ_STEP_CONFIRM);
  CHECK(wizConfirmA < wizConfirmB);
  fakeMillis() += 121000;   // > LEDTEST_TIMEOUT_MS - контрольний тест (ledtest) зупиняється сам
  ledTestCheckTimeout();
  CHECK_EQ(ledTestMode, (byte)LEDTEST_OFF);
  wizCheckTimeout();   // має побачити, що ledtest вже зупинився, і зняти оверрайд разом з майстром
  CHECK_EQ(wiz.step, (byte)WIZ_STEP_IDLE);
  CHECK_EQ(wizConfirmA, -1);
  CHECK_EQ(wizConfirmB, -1);
  CHECK_EQ(segsCfg.count, (byte)0);   // нічого не збережено
}

// ================= 5. handleWizardConfirm без "ok" читає неініціалізовану змінну =================
TEST(api_wizard_confirm_without_ok_is_a_400_not_garbage) {
  resetAll();
  setupStrip(50);
  wizStart(0, 9, "X");
  wizAnswer(WIZ_ANS_RED);
  wizAnswer(WIZ_ANS_GREEN);
  wizAnswer(WIZ_ANS_BLUE);
  Resp r = webPost("/api/wizard/confirm");   // без "ok" взагалі
  CHECK_EQ(r.code, 400);
  CHECK_EQ(wiz.step, (byte)WIZ_STEP_CONFIRM);   // запит відхилено - стан майстра не займаний сміттям
}

// ================= 6. будь-яка правка зони в SINGLE переписує slots[0] полем z.effect =================
TEST(bug6_editing_unrelated_zone_field_does_not_clobber_playlist_slot0) {
  resetAll();
  cfg.ledAm = 100;
  Zone z = makeZone("A", 0, 49);
  z.effect = 5;
  int idx = zoneWrite(-1, z);
  CHECK_EQ(idx, 0);
  PlaylistSlot s; s.effectId = 9; s.durationS = 10;
  PlaylistSlot slots[1] = {s};
  CHECK(zonePlaylistSetSlots(0, slots, 1));   // зона лишається в PL_MODE_SINGLE, slot0.effectId=9 != z.effect(5)
  CHECK_EQ(zonesCfg.zones[0].pl.slots[0].effectId, (byte)9);
  // правка ЛИШЕ bright через старий API - не мусить чіпати слот
  Resp r = webPost("/api/zones", {{"i", "0"}, {"bright", "100"}});
  CHECK_EQ(r.code, 200);
  CHECK_EQ(zonesCfg.zones[0].pl.slots[0].effectId, (byte)9);
  CHECK_EQ(zonesCfg.zones[0].bright, (byte)100);
  // а явна правка "eff" старим API так само синхронізує слот, як і раніше (сумісність збережена)
  r = webPost("/api/zones", {{"i", "0"}, {"eff", "7"}});
  CHECK_EQ(r.code, 200);
  CHECK_EQ(zonesCfg.zones[0].pl.slots[0].effectId, (byte)7);
}

// ================= 7. видалення зони не зсуває refZone; зміна режиму без ref скидає його в 0 =================
TEST(bug7_zone_delete_shifts_and_resets_playlist_refzone) {
  resetAll();
  cfg.ledAm = 100;
  zoneWrite(-1, makeZone("A", 0, 9));    // 0
  zoneWrite(-1, makeZone("B", 10, 19));  // 1
  zoneWrite(-1, makeZone("C", 20, 29));  // 2 - ціль
  zoneWrite(-1, makeZone("D", 30, 39));  // 3 - посилається на C (refZone=2)
  CHECK(zonePlaylistSetMode(3, PL_MODE_INHERIT, 2));
  zoneDelete(0);   // видаляємо A (0) - B,C,D зсуваються на 1 (стають 0,1,2); D (було 3) тепер 2
  CHECK_EQ(zonesCfg.zones[2].pl.refZone, (byte)1);   // було 2 (C), стало 1 - зсунулось разом з C
  CHECK_EQ(zonesCfg.zones[2].pl.mode, (byte)PL_MODE_INHERIT);
}

TEST(bug7_zone_delete_of_the_referenced_target_falls_back_to_single) {
  resetAll();
  cfg.ledAm = 100;
  zoneWrite(-1, makeZone("A", 0, 9));    // 0 - ціль
  zoneWrite(-1, makeZone("B", 10, 19));  // 1 - посилається на A
  CHECK(zonePlaylistSetMode(1, PL_MODE_SYNC, 0));
  zoneDelete(0);   // видаляємо саму ціль A
  CHECK_EQ(zonesCfg.zones[0].pl.mode, (byte)PL_MODE_SINGLE);   // впало на власні параметри, не на випадкову зону
  CHECK_EQ(zonesCfg.zones[0].pl.refZone, (byte)0);
}

TEST(bug7_mode_change_without_ref_keeps_previous_target) {
  resetAll();
  cfg.ledAm = 100;
  zoneWrite(-1, makeZone("A", 0, 9));
  zoneWrite(-1, makeZone("B", 10, 19));
  zoneWrite(-1, makeZone("C", 20, 29));
  CHECK(zonePlaylistSetMode(2, PL_MODE_INHERIT, 1));   // C успадковує B
  CHECK_EQ(zonesCfg.zones[2].pl.refZone, (byte)1);
  // перемикаємо режим через API без "ref" - ціль мусить лишитись 1, а не скинутись у 0
  Resp r = webPost("/api/zones/playlist/mode", {{"i", "2"}, {"mode", std::to_string(PL_MODE_SYNC)}});
  CHECK_EQ(r.code, 200);
  CHECK_EQ(zonesCfg.zones[2].pl.refZone, (byte)1);
  CHECK_EQ(zonesCfg.zones[2].pl.mode, (byte)PL_MODE_SYNC);
}

// ================= 8. /api/ledtest/start приймає неіснуючу ділянку чи LED =================
TEST(bug8_ledtest_start_rejects_nonexistent_segment) {
  resetAll();
  cfg.ledAm = 100;
  CHECK_EQ(segsCfg.count, (byte)0);
  CHECK(!ledTestStartManual(LEDTEST_T_SEGMENT, 0, 0, LEDTEST_C_RED));   // немає жодної ділянки
  CHECK_EQ(ledTestMode, (byte)LEDTEST_OFF);
}

TEST(bug8_ledtest_start_rejects_led_beyond_ledam) {
  resetAll();
  cfg.ledAm = 10;
  CHECK(!ledTestStartManual(LEDTEST_T_LED, 50, 0, LEDTEST_C_RED));   // 50 >= ledAm(10)
  CHECK_EQ(ledTestMode, (byte)LEDTEST_OFF);
}

TEST(api_ledtest_start_rejects_nonexistent_segment) {
  resetAll();
  cfg.ledAm = 100;
  Resp r = webPost("/api/ledtest/start", {{"target", "1"}, {"a", "0"}, {"color", "0"}});   // SEGMENT, немає жодної
  CHECK_EQ(r.code, 400);
  CHECK_EQ(ledTestMode, (byte)LEDTEST_OFF);
}

TEST(api_ledtest_start_rejects_led_beyond_ledam) {
  resetAll();
  cfg.ledAm = 10;
  Resp r = webPost("/api/ledtest/start", {{"target", "2"}, {"a", "50"}, {"color", "0"}});   // LED, за межею
  CHECK_EQ(r.code, 400);
  CHECK_EQ(ledTestMode, (byte)LEDTEST_OFF);
}
