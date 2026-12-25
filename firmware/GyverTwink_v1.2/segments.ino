// Фізичні ділянки стрічки (Cycle 03в): незалежний від зон і ефектів шар, що визначає порядок кольорових
// каналів за позицією пікселя (colorder.ino). CRUD і валідація - тут; застосування порядку під час виводу
// кадру - colorder.ino (jediна точка перетворення кольору, як і раніше).

static bool segFindOverlap(uint16_t start, uint16_t end, int excludeIdx) {
  for (int i = 0; i < segsCfg.count; i++) {
    if (i == excludeIdx) continue;
    const PhysicalSegment& s = segsCfg.segments[i];
    if (start <= s.endLed && s.startLed <= end) return true;
  }
  return false;
}

// індекс ділянки з ТОЧНО таким діапазоном (для майстра калібрування - rgbwizard.ino): повторна калібровка
// вже існуючої ділянки має редагувати саме її, а не намагатись створити нову, що неминуче "перетнеться" сама
// з собою через segWrite(-1, ...) і відмовить (баг, знайдений браузерними тестами).
int segFindExact(uint16_t start, uint16_t end) {
  for (int i = 0; i < segsCfg.count; i++) {
    if (segsCfg.segments[i].startLed == start && segsCfg.segments[i].endLed == end) return i;
  }
  return -1;
}

// перетинає [start,end] щось ІНШЕ, крім ділянки з точно таким самим діапазоном (якщо вона є) - саме це
// потрібно перевіряти на старті майстра: точний збіг - це майбутня правка (segFindExact), не конфлікт.
bool segOverlapsOtherThanExact(uint16_t start, uint16_t end) {
  return segFindOverlap(start, end, segFindExact(start, end));
}

static void segsSave() {
  EEsegs.update();
}

// сортування за startLed (вимога design.md - лише для передбачуваного порядку в UI, не впливає на мапінг)
static void segsSort() {
  for (int i = 1; i < segsCfg.count; i++) {
    PhysicalSegment key = segsCfg.segments[i];
    int j = i - 1;
    while (j >= 0 && segsCfg.segments[j].startLed > key.startLed) {
      segsCfg.segments[j + 1] = segsCfg.segments[j];
      j--;
    }
    segsCfg.segments[j + 1] = key;
  }
}

// захист від сміття в EEPROM (як zonesSanitize)
void segsSanitize() {
  if (segsCfg.count > MAX_SEGMENTS) segsCfg.count = 0;
  for (int i = 0; i < segsCfg.count; i++) {
    PhysicalSegment& s = segsCfg.segments[i];
    if (!segRangeValid(s.startLed, s.endLed)) { segsCfg.count = 0; break; }   // несумісне сміття - скинути блок цілком
    if (s.order >= ORDER_COUNT) s.order = ORDER_GRB;
    s.name[SEG_NAME_LEN] = '\0';
  }
}

// створити/оновити ділянку (idx<0 - нова, інакше індекс існуючої); повертає індекс або -1 (відмова, БЕЗ
// обрізання/видалення - design.md "Відмова без мовчазного обрізання")
int segWrite(int idx, const PhysicalSegment& src) {
  if (!segRangeValid(src.startLed, src.endLed)) return -1;
  if (idx < 0) {
    if (segsCfg.count >= MAX_SEGMENTS) return -1;
    if (segFindOverlap(src.startLed, src.endLed, -1)) return -1;
    segsCfg.segments[segsCfg.count] = src;
    idx = segsCfg.count++;
  } else {
    if (idx >= segsCfg.count) return -1;
    if (segFindOverlap(src.startLed, src.endLed, idx)) return -1;
    segsCfg.segments[idx] = src;
  }
  segsSort();
  segsSave();
  return idx;
}

bool segDelete(int idx) {
  if (idx < 0 || idx >= segsCfg.count) return false;
  for (int i = idx; i + 1 < segsCfg.count; i++) segsCfg.segments[i] = segsCfg.segments[i + 1];
  segsCfg.count--;
  segsSave();
  return true;
}

// попередження (не видалення) про ділянки поза новою межею cfg.ledAm - викликати після зміни ledAm
// (design.md "Перевірка при зміні кількості LED"); повертає кількість ділянок, що вийшли за межу.
int segsCountBeyond(uint16_t ledAm) {
  int n = 0;
  for (int i = 0; i < segsCfg.count; i++) {
    if (segsCfg.segments[i].endLed >= ledAm) n++;
  }
  return n;
}

// ---- міграція Cycle 02 Zone.order -> PhysicalSegment (QA-аудит п.5): одноразово при першому старті з новим
// EEPROM-блоком сегментів (EEsegs.begin() повернув 1 - блок щойно ініціалізовано дефолтами). Джерело - вже
// завантажена zonesCfg (поле Zone.order не змінювало формат між Cycle 02 і Cycle 03, лише стало "недіючим"
// для виводу, див. docs/AGENT3_EFFECTS_REPORT.md) - міграція не потребує читання сирих старих байтів EEPROM,
// на відміну від zonesMigrateLegacyV2 (там саме поле Zone виростало). Фактичний колір виводу лишається
// ідентичним: раніше colorder.ino читав z.order для діапазону зони, тепер той самий діапазон/порядок стає
// PhysicalSegment, а z.order більше не читається.
void segsMigrateFromZones() {
  // у Cycle 02 порядок зони діяв лише в режимі зон і лише для увімкненої зони
  if (zonesCfg.mode != ZONES_MODE_ZONES) return;
  for (int i = 0; i < zonesCfg.count && segsCfg.count < MAX_SEGMENTS; i++) {
    const Zone& z = zonesCfg.zones[i];
    if (!zoneEnabled(z)) continue;
    if (z.order == colorOrder.order) continue;   // співпадає з глобальним - окрема ділянка не потрібна
    if (segFindOverlap(z.start, z.end, -1)) continue;   // малоймовірно (зони не перетинаються), але безпечно
    PhysicalSegment s;
    strncpy(s.name, z.name, SEG_NAME_LEN);
    s.name[SEG_NAME_LEN] = '\0';
    s.startLed = z.start;
    s.endLed = z.end;
    s.order = z.order;
    segsCfg.segments[segsCfg.count++] = s;
  }
  segsSort();
  segsSave();
  // Якщо зон з власним порядком було більше, ніж влізло в MAX_SEGMENTS - решта лишається без фізичної
  // ділянки (вивід для них підміняється глобальним порядком) - задокументована межа, не аварія; на практиці
  // малоймовірно (MAX_SEGMENTS=12 істотно більше за типову кількість зон з нестандартним порядком).
}
