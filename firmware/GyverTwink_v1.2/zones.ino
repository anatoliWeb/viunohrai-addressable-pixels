// Зоны: независимые диапазоны пикселей на одном DATA-выходе (GyverTwink Cycle 02).
// Хранение и CRUD - здесь; сам рендер эффекта по зоне - effects.ino (общий рендерер, без дублирования),
// вывод с учётом порядка цветов по зоне - colorder.ino. Веб API - web.ino.

// диапазон в границах LED_MAX и начало не после конца
static bool zoneRangeValid(uint16_t start, uint16_t end) {
  return start <= end && end < LED_MAX;
}

// подсветить зону сплошным белым (проверка границ), эффекты на это время отключены - как у ledHighlight.
// Определены здесь (раньше zoneDelete, который гасит подсветку удаляемой зоны) - порядок важен для хост-сборки
// тестов (plain #include); реальная сборка Arduino/PlatformIO сама находит прототипы по всему скетчу.
void zoneHighlight(int idx) {
  if (idx < 0 || idx >= zonesCfg.count) return;
  const Zone& z = zonesCfg.zones[idx];
  calibF = true;
  strip->clearLedData();
  int b = min((int)z.end + 1, (int)cfg.ledAm);
  for (int i = z.start; i < b; i++) leds[i] = CRGB::White;
  ledsShow(200);
  zoneHlIdx = idx;
  hlTmr.restart();
}

void zoneHighlightOff() {
  hlTmr.stop();
  calibF = false;
  zoneHlIdx = -1;
  strip->clearLedData();
  ledsShow(0);
}

// имя зоны: та же схема, что и sceneCleanName (scenes.ino), но предел - ZONE_NAME_LEN байт.
// Возвращает длину в out или -1, если имя пустое, не UTF-8 или содержит управляющие символы.
int zoneCleanName(const char* in, char* out) {
  int n = 0;
  size_t i = 0;
  while (in[i] && n < ZONE_NAME_LEN) {
    byte c = in[i];
    int len = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 0;
    if (len == 0) return -1;
    for (int k = 1; k < len; k++) {
      if (((byte)in[i + k] & 0xC0) != 0x80) return -1;
    }
    if (len == 1 && (c < 0x20 || c == 0x7F)) return -1;
    if (n + len > ZONE_NAME_LEN) break;
    for (int k = 0; k < len; k++) out[n++] = in[i + k];
    i += len;
  }
  for (; in[i]; i++) {
    if ((byte)in[i] < 0x20 || (byte)in[i] == 0x7F) return -1;
  }
  for (int k = 0; k < n; k++) {
    if (out[k] == '"' || out[k] == '\\') out[k] = '\'';
  }
  out[n] = '\0';
  bool blank = true;
  for (int k = 0; k < n; k++) blank &= out[k] == ' ';
  return blank ? -1 : n;
}

// пересекается ли [start,end] хотя бы с одной зоной, кроме excludeIdx (-1 - без исключения)
static int zoneFindOverlap(uint16_t start, uint16_t end, int excludeIdx) {
  for (int i = 0; i < zonesCfg.count; i++) {
    if (i == excludeIdx) continue;
    const Zone& z = zonesCfg.zones[i];
    if (start <= z.end && z.start <= end) return i;
  }
  return -1;
}

static void zonesSave() {
  EEzones.update();
}

// мусор в playlist (Cycle 03) - тот же приём, что и zonesSanitize ниже для самой зоны
void zonePlaylistSanitize(Playlist& pl) {
  if (pl.mode >= PL_MODE_COUNT) pl.mode = PL_MODE_SINGLE;
  if (pl.count > PLAYLIST_MAX) pl.count = 0;
  if (pl.refZone >= MAX_ZONES) pl.refZone = 0;
  for (byte i = 0; i < pl.count; i++) {
    if (pl.slots[i].effectId >= EFFECT_COUNT) pl.slots[i].effectId = 0;
  }
}

// защита от мусора в EEPROM (как cfg.ledAm в setup())
void zonesSanitize() {
  if (zonesCfg.mode != ZONES_MODE_GLOBAL && zonesCfg.mode != ZONES_MODE_ZONES) zonesCfg.mode = ZONES_MODE_GLOBAL;
  if (zonesCfg.count > MAX_ZONES) zonesCfg.count = 0;
  for (int i = 0; i < zonesCfg.count; i++) {
    Zone& z = zonesCfg.zones[i];
    if (!zoneRangeValid(z.start, z.end)) { z.start = 0; z.end = 0; z.flags &= ~ZONE_FLAG_ENABLED; }
    if (z.order >= ORDER_COUNT) z.order = ORDER_GRB;
    z.name[ZONE_NAME_LEN] = '\0';
    zonePlaylistSanitize(z.pl);
  }
}

// слот 0 (SINGLE) всегда зеркалит z.effect - инвариант, нужный для совместимости со старым API (web.ino: "eff"
// меняет z.effect напрямую, ничего не зная о playlist); без этого старый веб-интерфейс показывал бы устаревший
// эффект слота после правки через новый API, и наоборот.
static void zoneSyncSingleSlot(Zone& z) {
  if (z.pl.mode == PL_MODE_SINGLE && z.pl.count >= 1) z.pl.slots[0].effectId = z.effect;
}

void zonesSetMode(byte mode) {
  zonesCfg.mode = mode == ZONES_MODE_ZONES ? ZONES_MODE_ZONES : ZONES_MODE_GLOBAL;
  zonesSave();
}

// создать (idx < 0 в вызывающем коде) или обновить зону idx; возвращает итоговый индекс или -1 (нет места/конфликт).
// syncSingleSlot=false - НЕ зеркалить z.effect в slots[0] (нужно для правки зоны по полям, не касающимся
// эффекта/playlist: иначе любая правка, например яркости, через /api/zones молча затирала бы slots[0],
// заданный напрямую через /api/zones/playlist/slot, назад на устаревший z.effect - исправлено как баг).
int zoneWrite(int idx, const Zone& src, bool syncSingleSlot) {
  if (!zoneRangeValid(src.start, src.end)) return -1;
  if (zoneFindOverlap(src.start, src.end, idx) >= 0) return -1;
  Zone z = src;
  zonePlaylistSanitize(z.pl);
  if (syncSingleSlot) zoneSyncSingleSlot(z);
  if (idx >= 0 && idx < zonesCfg.count) {
    zonesCfg.zones[idx] = z;
    zonesSave();
    return idx;
  }
  if (zonesCfg.count >= MAX_ZONES) return -1;
  zonesCfg.zones[zonesCfg.count] = z;
  int newIdx = zonesCfg.count;
  zonesCfg.count++;
  zonesSave();
  return newIdx;
}

// старая сигнатура (завжди синхронізує slots[0]) - окрема перегрузка, не параметр за замовчуванням: генератор
// прототипів Arduino (ctags) не розпізнає сигнатуру з "= true" і взагалі не створює прототип, через що
// справжня збірка (pio run) падала з "zoneWrite was not declared" у файлах, що йдуть РАНІШЕ zones.ino за
// абеткою (web.ino) - host-тести (ручний порядок #include в host_env.h) цього не ловлять.
int zoneWrite(int idx, const Zone& src) {
  return zoneWrite(idx, src, true);
}

bool zoneDelete(int idx) {
  if (idx < 0 || idx >= zonesCfg.count) return false;
  for (int i = idx; i + 1 < zonesCfg.count; i++) zonesCfg.zones[i] = zonesCfg.zones[i + 1];
  zonesCfg.count--;
  // індекси зон після видаленої зсунулись на 1 - posZone.pl.refZone (INHERIT/SYNC) має зсунутись так само,
  // інакше після видалення зони 0 playlist, що посилався на зону 5, почне посилатись на тодішню зону 4 (баг).
  // Якщо ціль - саме видалена зона, посилання втратило сенс: падаємо на SINGLE (власні параметри), а не на
  // випадкову зону, яка опинилась на цьому індексі після зсуву.
  for (int i = 0; i < zonesCfg.count; i++) {
    Playlist& pl = zonesCfg.zones[i].pl;
    if (pl.mode != PL_MODE_INHERIT && pl.mode != PL_MODE_SYNC) continue;
    if (pl.refZone == idx) { pl.mode = PL_MODE_SINGLE; pl.refZone = 0; }
    else if (pl.refZone > idx) pl.refZone--;
  }
  if (zoneHlIdx == idx) zoneHighlightOff();
  else if (zoneHlIdx > idx) zoneHlIdx--;   // индексы после удалённой сдвинулись
  zonesSave();
  return true;
}

// ---- міграція формату Cycle 02 → Cycle 03 (додано Zone.pl) --------------------------------------------
// Старий Zone (без playlist) - лишається точним префіксом нового (нові поля лише в кінці), тож зчитуємо
// старий блок EEPROM вручну структурою тієї самої форми, ДО виклику EEzones.begin(): інакше EEManager сам
// перепише блок дефолтами, щойно побачить, що ключ на НОВОМУ (більшому через Playlist) місці не збігається -
// бібліотека не версіонує формат, лише перевіряє один байт-ключ у фіксованій позиції (EEManager.h, begin()).
struct ZoneLegacyV2 {
  char name[ZONE_NAME_LEN + 1] = "";
  uint16_t start = 0;
  uint16_t end = 0;
  byte effect = 0;
  byte bright = 255;
  byte speed = 150;
  byte scale = 50;
  byte order = ORDER_GRB;
  byte flags = ZONE_FLAG_ENABLED;
  byte colR = 255, colG = 255, colB = 255;
};
struct ZonesCfgLegacyV2 {
  byte mode = ZONES_MODE_GLOBAL;
  byte count = 0;
  ZoneLegacyV2 zones[MAX_ZONES];
};

// true - знайдено й перенесено старий блок (Cycle 02, ключ 'a' на старому місці); значення вже в zonesCfg,
// EEzones.begin(addr, ZONES_KEY) після цього виклику лише запише їх під новим ключем (ключ точно не збігається).
// false - нічого переносити (нова установка, чи вже раніше мігровано, чи сміття в EEPROM) - begin() піде звичним шляхом.
bool zonesMigrateLegacyV2(uint16_t addr) {
  uint16_t newSize = sizeof(ZonesCfg);
  if (EEPROM.read(addr + newSize) == ZONES_KEY) return false;   // новий блок уже є - нічого не робимо
  uint16_t oldSize = sizeof(ZonesCfgLegacyV2);
  if (EEPROM.read(addr + oldSize) != 'a') return false;   // старого блоку (Cycle 02) немає - чиста установка
  ZonesCfgLegacyV2 old;
  uint8_t* p = (uint8_t*)&old;
  for (uint16_t i = 0; i < oldSize; i++) p[i] = EEPROM.read(addr + i);
  if (old.mode != ZONES_MODE_GLOBAL && old.mode != ZONES_MODE_ZONES) return false;   // сміття - не переносимо
  if (old.count > MAX_ZONES) return false;
  zonesCfg.mode = old.mode;
  zonesCfg.count = old.count;
  for (int i = 0; i < old.count; i++) {
    Zone& z = zonesCfg.zones[i];
    z = Zone();   // pl лишається за замовчуванням (PL_MODE_SINGLE, count=0) - рендер читає z.effect/scale/speed
                   // напряму, так само, як це робила Cycle 02 зона: жодної втрати налаштувань.
    memcpy(z.name, old.zones[i].name, sizeof(z.name));
    z.start = old.zones[i].start;
    z.end = old.zones[i].end;
    z.effect = old.zones[i].effect;
    z.bright = old.zones[i].bright;
    z.speed = old.zones[i].speed;
    z.scale = old.zones[i].scale;
    z.order = old.zones[i].order;
    z.flags = old.zones[i].flags;
    z.colR = old.zones[i].colR;
    z.colG = old.zones[i].colG;
    z.colB = old.zones[i].colB;
  }
  return true;
}

// ---- playlist CRUD (Cycle 03): web.ino викликає ці функції, сам формат EEPROM не чіпає напряму ----

// режим + ціль посилання (INHERIT/SYNC); скидає рантайм-крок на 0 (новий режим починає life заново, вимога
// design.md - крок відтворення не версіонується і не переноситься між режимами)
bool zonePlaylistSetMode(int zi, byte mode, byte refZone) {
  if (zi < 0 || zi >= zonesCfg.count || mode >= PL_MODE_COUNT) return false;
  Zone& z = zonesCfg.zones[zi];
  z.pl.mode = mode;
  z.pl.refZone = refZone;
  zoneRt[zi].plIdx = 0;
  zoneRt[zi].plStepStartMs = 0;
  zonesSave();
  return true;
}

// заміна усього списку ефектів разом з порядком (порядок = порядок масиву - редагування порядку є перезаписом)
bool zonePlaylistSetSlots(int zi, const PlaylistSlot* slots, byte count) {
  if (zi < 0 || zi >= zonesCfg.count || count > PLAYLIST_MAX) return false;
  Zone& z = zonesCfg.zones[zi];
  z.pl.count = count;
  for (byte i = 0; i < count; i++) z.pl.slots[i] = slots[i];
  zonePlaylistSanitize(z.pl);
  // zoneSyncSingleSlot НЕ викликається тут навмисно: якщо зона ще в режимі SINGLE (типово для щойно створеної
  // зони, поки користувач не перемкнув режим), він перезаписав би щойно введений slots[0] назад на z.effect -
  // синхронізація актуальна лише в напрямку "стара API (z.effect) -> слот", не навпаки (див. zoneWrite).
  zoneRt[zi].plIdx = 0;
  zoneRt[zi].plStepStartMs = 0;
  zonesSave();
  return true;
}

bool zonePlaylistCopy(int fromZi, int toZi) {
  if (fromZi < 0 || fromZi >= zonesCfg.count || toZi < 0 || toZi >= zonesCfg.count || fromZi == toZi) return false;
  zonesCfg.zones[toZi].pl = zonesCfg.zones[fromZi].pl;
  zoneRt[toZi].plIdx = 0;
  zoneRt[toZi].plStepStartMs = 0;
  zonesSave();
  return true;
}

// ручний перехід до наступного кроку (SEQUENTIAL/RANDOM) - перемикає негайно, таймер кроку запускається заново
bool zonePlaylistNext(int zi) {
  if (zi < 0 || zi >= zonesCfg.count) return false;
  Playlist& pl = zonesCfg.zones[zi].pl;
  if (pl.count == 0 || (pl.mode != PL_MODE_SEQUENTIAL && pl.mode != PL_MODE_RANDOM)) return false;
  ZoneRuntime& rt = zoneRt[zi];
  if (pl.mode == PL_MODE_RANDOM && pl.count > 1) {
    byte next;
    do { next = random(pl.count); } while (next == rt.plIdx);
    rt.plIdx = next;
  } else {
    rt.plIdx = (rt.plIdx + 1) % pl.count;
  }
  rt.plStepStartMs = millis();
  return true;
}

// активний зараз ID ефекту зони (для відображення у вебUI) - лише читання, без просування таймера.
// INHERIT/SYNC на ціль, яка сама INHERIT/SYNC, не підтримується (як і в рендері) - падає на z.effect.
byte zonePlaylistActiveEffect(int zi) {
  if (zi < 0 || zi >= zonesCfg.count) return 0;
  Zone& z = zonesCfg.zones[zi];
  if (z.pl.mode == PL_MODE_SINGLE) return z.pl.count >= 1 ? z.pl.slots[0].effectId : z.effect;
  if (z.pl.mode == PL_MODE_OFF) return z.effect;
  if (z.pl.mode == PL_MODE_SEQUENTIAL || z.pl.mode == PL_MODE_RANDOM) {
    if (z.pl.count == 0) return z.effect;
    return z.pl.slots[zoneRt[zi].plIdx < z.pl.count ? zoneRt[zi].plIdx : 0].effectId;
  }
  int t = z.pl.refZone;
  if (z.pl.mode == PL_MODE_SYNC) {
    if (z.pl.count == 0) return z.effect;
    bool targetHasStep = t >= 0 && t < zonesCfg.count && t != zi &&
                          (zonesCfg.zones[t].pl.mode == PL_MODE_SEQUENTIAL || zonesCfg.zones[t].pl.mode == PL_MODE_RANDOM) &&
                          zonesCfg.zones[t].pl.count > 0;
    // лише читання - не просуває таймер; якщо ціль не веде власний крок, показуємо поточний (а не наступний)
    // крок власного розкладу зони z, той самий, що й у рендері на цьому ж кадрі
    byte idx = targetHasStep ? (byte)(zoneRt[t].plIdx % z.pl.count) : (byte)(zoneRt[zi].plIdx % z.pl.count);
    return z.pl.slots[idx].effectId;
  }
  if (t < 0 || t >= zonesCfg.count || t == zi) return z.effect;
  Zone& tz = zonesCfg.zones[t];
  if (tz.pl.mode == PL_MODE_INHERIT || tz.pl.mode == PL_MODE_SYNC) return z.effect;   // ланцюжок - не підтримано
  return zonePlaylistActiveEffect(t);   // INHERIT: ціль вже гарантовано "проста" - один рівень без циклу
}

// ---- демонстраційні пресети наборів (Cycle 03) - редаговані після застосування, не прив'язані до форми
// гірлянди. struct DemoPreset/DEMO_PRESET_COUNT/DEMO_PRESETS - у types.h (web.ino звертається до масиву
// напряму, а в реальній збірці Arduino web.ino йде за абеткою РАНІШЕ zones.ino). ----
bool zonePlaylistApplyPreset(int zi, byte presetIdx) {
  if (zi < 0 || zi >= zonesCfg.count || presetIdx >= DEMO_PRESET_COUNT) return false;
  const DemoPreset& p = DEMO_PRESETS[presetIdx];
  Zone& z = zonesCfg.zones[zi];
  z.pl = Playlist();
  z.pl.mode = p.mode;
  z.pl.count = p.count;
  for (byte i = 0; i < p.count; i++) {
    z.pl.slots[i] = PlaylistSlot();
    z.pl.slots[i].effectId = p.effectIds[i];
    z.pl.slots[i].durationS = p.durationsS[i];
  }
  zoneRt[zi].plIdx = 0;
  zoneRt[zi].plStepStartMs = 0;
  zonesSave();
  return true;
}

// пресет «Ялинка 450»: Ялинка 0-399, Зірка 400-449 (нумерация пользователя 1-400 и 401-450); требует ledAm == 450,
// чтобы не создать зоны за пределами реально подключённой ленты. Порядок цветов наследуется от текущего глобального.
bool zonesApplyTree450() {
  if (cfg.ledAm != 450) return false;
  if (zonesCfg.count + 2 > MAX_ZONES) return false;
  Zone a;
  strncpy(a.name, "Ялинка", ZONE_NAME_LEN);
  a.name[ZONE_NAME_LEN] = '\0';
  a.start = 0;
  a.end = 399;
  a.order = colorOrder.order;
  Zone b;
  strncpy(b.name, "Зірка", ZONE_NAME_LEN);
  b.name[ZONE_NAME_LEN] = '\0';
  b.start = 400;
  b.end = 449;
  b.order = colorOrder.order;
  if (zoneFindOverlap(a.start, a.end, -1) >= 0 || zoneFindOverlap(b.start, b.end, -1) >= 0) return false;
  if (zoneWrite(-1, a) < 0) return false;
  if (zoneWrite(-1, b) < 0) return false;
  return true;
}
