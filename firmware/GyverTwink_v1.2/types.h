// Структуры данных, которые хранятся в EEPROM.
// Вынесены в заголовок, чтобы их же использовали хост-тесты (tests/).
// ВАЖНО: размеры и порядок полей менять нельзя - сдвинутся адреса блоков и сбросится калибровка.
// Перед подключением должны быть определены POWER_LIMIT_MA и типы Arduino (byte, uint16_t).
#pragma once

#ifndef GT_DEFAULT_LED_AMOUNT
#define GT_DEFAULT_LED_AMOUNT 50
#endif

// Координаты светодиодов хранятся в двух блоках EEPROM: первые XY_BASE (500) - исторический блок xy (его размер и ключ менять нельзя,
// иначе сбросится калибровка и сдвинутся все блоки за ним), остальные (до LED_MAX) - отдельный блок xyHi в самом конце памяти.
#define XY_BASE 500

#define ACTIVE_PALETTES 11
// Эффекты 0..21 - палитры (градиент и шум), 22.. - новые (effects.ino). Новые эффекты хранят настройки в отдельном блоке EEPROM
// в конце (effsX): блок effs[22] менять нельзя, иначе сдвинутся адреса и сбросится калибровка.
#define EXT_EFFECTS 6
// «Огонь v2» (последний эффект блока effsX) хранит настройки в своём блоке EEPROM (fire2): блок effsX не растёт,
// иначе сдвинутся расписание и токен. EFFECT_COUNT определён ниже, после новых эффектов Cycle 03 (EXT_EFFECTS2).
#define FIRE2_EFF (ACTIVE_PALETTES * 2 + EXT_EFFECTS)
// индексы внутри effsX[EXT_EFFECTS] (effects.ino: fxColor/renderEffect); здесь, а не в effects.ino, потому что
// zones.ino (DEMO_PRESETS) подключается раньше effects.ino (host_env.h) и тоже на них ссылается.
#define FX_TWINKLE 0   // мерцание звёзд
#define FX_CHASE 1     // бегущие огни
#define FX_FIRE 2      // огонь
#define FX_BREATH 3    // дыхание
#define FX_WAVE_Y 4    // волны по высоте
#define FX_WAVE_R 5    // волны от центра
#define FX_FIRE2 6     // огонь v2 (номер эффекта FIRE2_EFF, настройки в fire2)

struct Cfg {
  uint16_t ledAm = GT_DEFAULT_LED_AMOUNT;
  bool power = 1;
  byte bright = 100;
  bool autoCh = 0;
  bool rndCh = 0;
  byte prdCh = 1;
  bool turnOff = 0;
  byte offTmr = 60;
};

struct MM {
  byte minY = 0;
  byte maxY = 255;
  byte minX = 0;
  byte maxX = 255;
  byte w = 255;
  byte h = 255;
};

// настройки питания лежат в отдельном блоке в конце EEPROM,
// чтобы не сдвигать блоки с калибровкой (иначе после обновления пришлось бы калибровать заново)
struct Pwr {
  uint16_t maxMa = POWER_LIMIT_MA;
};

// порядок цветов ленты (colorder.ino): FastLED настроен на RGB, а ленте цвета уходят в выбранном порядке; блок EEPROM в конце.
// ORDER_PERM[порядок][k] - какой логический канал (0 R, 1 G, 2 B) идёт в k-м байте, который получает лента.
// Порядки: 0 RGB, 1 RBG, 2 GRB (по умолчанию, как было до настройки), 3 GBR, 4 BRG, 5 BGR.
#define ORDER_COUNT 6
#define ORDER_RGB 0
#define ORDER_GRB 2
struct ColorOrder {
  byte order = ORDER_GRB;
};
extern ColorOrder colorOrder;
static const byte ORDER_PERM[ORDER_COUNT][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};

struct Effects {
  bool fav = true;
  byte scale = 50;
  byte speed = 150;
};

// «Огонь v2»: общие настройки, три параметра формы (0..255) и цвета шести уровней жара, блок EEPROM в самом конце
#define FIRE2_LEVELS 6
struct Fire2 {
  Effects e;
  byte shape = 120;     // колпак: насколько гаснет пламя к краям и к верху
  byte sparks = 80;     // искры над пламенем
  byte flicker = 100;   // трепет: быстрый мелкий шум поверх плавного
  // цвета уровней жара от самого холодного (0) до самого горячего (5), между ними цвет плавно переходит; по умолчанию - как на фото костра:
  // чёрная «шапка», тёмно-бордовый, красный, красно-оранжевый, жёлто-оранжевый, светло-жёлтый (без чисто белого)
  byte col[FIRE2_LEVELS][3] = {{0, 0, 0}, {70, 6, 0}, {190, 18, 0}, {255, 70, 0}, {255, 140, 8}, {255, 205, 60}};
};

// ---- нові ефекти Cycle 03 (effects.ino): лінійний накопичувач фази (не countP), власний блок EEPROM в кінці ----
#define EXT_EFFECTS2 3
#define FX2_PULSE 0    // пульс/дихання одним кольором палітри (лінійна швидкість, перенесено з Pixel Lab)
#define FX2_COMET_DOWN 1   // метеор кожні 2 секунди зверху вниз
#define FX2_COMET_UP 2     // те саме знизу вгору
#define EXT2_BASE (FIRE2_EFF + 1)
#define METEOR_EFF (EXT2_BASE + EXT_EFFECTS2)   // метеор-заливка, власний блок EEPROM після SegmentsCfg
#define EFFECT_COUNT (METEOR_EFF + 1)

// ---- реєстр ефектів (Cycle 03, effects.ino): стабільний ID (= effAt()) → категорія + маска параметрів для
// вебUI. Тип і макроси - тут (не в effects.ino), бо генератор прототипів Arduino вставляє прототип
// effectDescriptor() на самому початку файла (ще до effects.ino) - той самий прийом, що й у Scene вище. ----
#define EFF_CAT_GRADIENT 0
#define EFF_CAT_NOISE 1
#define EFF_CAT_SPARKLE 2
#define EFF_CAT_CHASE 3
#define EFF_CAT_FIRE 4
#define EFF_CAT_WAVE 5
#define EFF_CAT_BREATH 6
#define EFF_CAT_COMET 7

#define PARAM_BRIGHTNESS 0x01
#define PARAM_SPEED 0x02
#define PARAM_DIRECTION 0x04
#define PARAM_COLOR2 0x08      // зарезервовано: окремого поля "другий колір" у сховищі ефекту зараз немає
#define PARAM_TAIL 0x10
#define PARAM_DENSITY 0x20
#define PARAM_SCALE 0x40
#define PARAM_PALETTE 0x80

struct EffectDescriptor {
  byte category;
  byte paramsMask;
};

// ---- playlist (Cycle 03, effects.ino): результат одного кроку для контексту (зони) - що саме показувати
// зараз. Тип тут з тієї ж причини, що й EffectDescriptor вище (прототип plResolveOwn() генерується раніше). ----
struct PlActive {
  byte effectId;
  byte scale, speed, bright;
  bool useColor;
  byte colR, colG, colB;
  bool reverse;
};

extern Effects effs[ACTIVE_PALETTES * 2];
extern Effects effsX[EXT_EFFECTS];
extern Effects effsX2[EXT_EFFECTS2];
extern Fire2 fire2;
extern Effects meteorFx;

// настройки эффекта по общему номеру 0..EFFECT_COUNT-1
inline Effects& effAt(byte n) {
  if (n >= METEOR_EFF) return meteorFx;
  if (n >= EXT2_BASE) return effsX2[n - EXT2_BASE];
  if (n >= FIRE2_EFF) return fire2.e;
  return n < ACTIVE_PALETTES * 2 ? effs[n] : effsX[n - ACTIVE_PALETTES * 2];
}

// значения новых эффектов по умолчанию: масштаб и скорость подобраны под каждый, в избранное по умолчанию не входят
// (иначе после обновления автосмена начала бы показывать их без ведома владельца)
inline void fxDefaults(Effects* fx) {
  static const byte sc[EXT_EFFECTS] = {50, 64, 50, 10, 40, 40};
  static const byte sp[EXT_EFFECTS] = {120, 160, 170, 140, 150, 150};
  for (byte i = 0; i < EXT_EFFECTS; i++) {
    fx[i].fav = true;   // новые эффекты сразу участвуют в автосмене и в переборе кнопкой
    fx[i].scale = sc[i];
    fx[i].speed = sp[i];
  }
}

// значения нових ефектів Cycle 03 за замовчуванням: НЕ в обрані (математика ще не перевірена на залізі,
// додавати в автозміну без відома власника недоречно - те саме міркування, що й біля fxDefaults вище)
inline void fxDefaults2(Effects* fx) {
  static const byte sc[EXT_EFFECTS2] = {0, 80, 80};
  static const byte sp[EXT_EFFECTS2] = {190, 143, 143};   // FX2_PULSE: 150-200 рекомендовано Pixel Lab (пряма лінійна формула)
  for (byte i = 0; i < EXT_EFFECTS2; i++) {
    fx[i].fav = false;
    fx[i].scale = sc[i];
    fx[i].speed = sp[i];
  }
}

// ефекти 30 і 31: як часто вилітає метеор і якими кольорами по черзі фарбує (count = 0 - веселка)
#define METEOR_COLORS 6
#define METEOR_INTERVAL_MAX 20
struct MeteorCfg {
  byte interval = 2;   // секунди
  byte count = 0;
  byte col[METEOR_COLORS][3] = {};
};
extern MeteorCfg meteorCfg[2];   // [0] - вниз (FX2_COMET_DOWN), [1] - вгору (FX2_COMET_UP)

inline Effects meteorDefaults() {
  Effects e;
  e.scale = 90;
  e.speed = 136;
  return e;
}

// значения «Огня v2» по умолчанию (прочитанный из EEPROM блок их заменит)
inline void fire2Defaults(Fire2& f) {
  f = Fire2();
  f.e.fav = true;
  f.e.scale = 50;
  f.e.speed = 170;
}

// ---- расписание (schedule.ino): отдельный блок EEPROM в конце ----
#define SCHED_CLOCK 0     // событие в заданное время суток
#define SCHED_SUNSET 1    // относительно заката
#define SCHED_SUNRISE 2   // относительно рассвета

struct Sched {
  int16_t tz = 0;       // сдвиг местного времени от UTC, минуты (постоянный: на летнее время переходят вручную)
  int16_t lat = 0;      // широта, сотые доли градуса (север +)
  int16_t lon = 0;      // долгота, сотые доли градуса (восток +)
  int16_t onV = 1080;   // включение: минуты суток (SCHED_CLOCK) или смещение в минутах от заката/рассвета; по умолчанию 18:00
  int16_t offV = 1380;  // выключение; по умолчанию 23:00
  bool en = 0;
  byte days = 127;      // дни недели: бит 0 - понедельник ... бит 6 - воскресенье
  byte onT = SCHED_CLOCK;
  byte offT = SCHED_CLOCK;
};

// ---- защита доступа токеном (guard.ino): отдельный блок EEPROM в конце ----
// Имена без слов auth/access: они пересекаются с SDK ESP8266 (AUTH_MAX и др.) и POSIX.
#define TOKEN_MIN 8
#define TOKEN_MAX 32

struct Guard {
  char token[TOKEN_MAX + 1] = "";   // пусто - защита выключена
  byte udpOpen = 1;                 // 1 - команды записи по UDP (приложение) принимаются и при включённом токене
};

// ---- сцены (scenes.ino): типы здесь, потому что генератор прототипов Arduino вставляет их в начало скетча,
// и сигнатуры функций со структурами в .ino-вкладках не компилируются ("'Scene' does not name a type") ----
#define SCENE_SLOTS 8
#define SCENE_NAME_LEN 16   // байт (в UTF-8 кириллица занимает 2 байта на букву)

// формат файла версии 2: запись версии 1 (SceneV1, до новых эффектов) плюс настройки новых эффектов в конце
struct Scene {
  byte used;
  char name[SCENE_NAME_LEN + 1];
  byte bright;
  byte autoCh;
  byte rndCh;
  byte prdCh;
  byte curEff;
  Effects effs[ACTIVE_PALETTES * 2];
  Effects fx[EXT_EFFECTS];
};
static_assert(sizeof(Scene) == 1 + SCENE_NAME_LEN + 1 + 5 + 3 * (ACTIVE_PALETTES * 2 + EXT_EFFECTS), "размер Scene - формат файла, менять нельзя");

// запись версии 1: читается только при переходе со старой прошивки (scenesLoad)
struct SceneV1 {
  byte used;
  char name[SCENE_NAME_LEN + 1];
  byte bright;
  byte autoCh;
  byte rndCh;
  byte prdCh;
  byte curEff;
  Effects effs[ACTIVE_PALETTES * 2];
};
static_assert(sizeof(SceneV1) == 1 + SCENE_NAME_LEN + 1 + 5 + 3 * ACTIVE_PALETTES * 2, "размер SceneV1 - формат файла, менять нельзя");

// дополнения сцены - отдельный файл на слот /x<слот>.bin (scenes.ino): настройки «Огня v2» и, если выбрано при сохранении,
// схема светодиодов (число светодиодов, границы карты и координаты). Основной файл сцен при этом не меняется.
// После заголовка идут: Fire2 (fireSize байт, если fireSize > 0), затем при flags & 1 - MM и n пар координат.
#define SCENE_X_VERSION 1
#define SCENE_X_MAP 1
struct SceneExtraHeader {
  byte magic[2];    // 'G', 'X'
  byte version;     // SCENE_X_VERSION
  byte flags;       // SCENE_X_MAP - в файле есть схема
  byte fireSize;    // размер Fire2 в файле (0 - настроек огня нет)
  byte reserved;
  uint16_t n;       // число светодиодов схемы (0 без схемы)
  uint16_t sum;     // Fletcher-16 по данным после заголовка
};

// заголовок файла: версия формата, число слотов и контрольная сумма записей
struct SceneHeader {
  char magic[2];
  byte version;
  byte slots;
  uint16_t sum;
};

// ---- списки ефектів на зону (Cycle 03, playlist): zones.ino/effects.ino, API web.ino ----
// Обмеження PLAYLIST_MAX - бюджет EEPROM (MAX_ZONES * sizeof(Playlist), зони - останній блок, ESP8266 EEPROM.length() <= 4096).
#define PLAYLIST_MAX 4

#define PL_MODE_SINGLE 0       // один ефект: якщо count==0 - це z.effect/z.scale/z.speed (сумісність з Cycle 02), інакше slots[0]
#define PL_MODE_INHERIT 1      // копіювати активний ефект і параметри зони refZone цілком (без власних перевизначень)
#define PL_MODE_SEQUENTIAL 2   // по черзі за збереженим порядком slots[0..count), по колу
#define PL_MODE_RANDOM 3       // випадковий з slots[0..count), без повтору того самого індексу двічі поспіль
#define PL_MODE_SYNC 4         // крок (plIdx) як у зони refZone, власний список ефектів і параметри
#define PL_MODE_OFF 5          // зона вимкнена (чорна), як і ZONE_FLAG_ENABLED=0
#define PL_MODE_COUNT 6

// біти ovFlags слота: яке поле перевизначує параметри зони за замовчуванням лише для часу показу цього ефекту
#define OV_BRIGHT 0x01
#define OV_SPEED 0x02
#define OV_SCALE 0x04
#define OV_COLOR 0x08
#define OV_DIRECTION 0x10
// Порядок кольорів НЕ є параметром зони/playlist (виправлення QA-аудиту, design.md "Independent Zone Effect
// Playlists"): він належить виключно PhysicalSegment (Cycle 03в) - окремому шару, що мапиться на позицію
// пікселя, а не на зону чи ефект у списку. Тому в ovFlags/PlaylistSlot немає біта для порядку кольорів.

struct PlaylistSlot {
  byte effectId = 0;
  byte durationS = 10;   // тривалість кроку, с; 0 - нескінченно (не перемикати автоматично)
  byte ovFlags = 0;
  byte ovBright = 255;
  byte ovSpeed = 150;
  byte ovScale = 50;
  byte ovColR = 255, ovColG = 255, ovColB = 255;
  byte ovDirection = 1;   // діє лише з OV_DIRECTION: 1 - вперед, 0 - назад
};

struct Playlist {
  byte mode = PL_MODE_SINGLE;
  byte count = 0;    // скільки slots[] реально використовується, 0..PLAYLIST_MAX
  byte refZone = 0;  // для INHERIT/SYNC: індекс зони-цілі в zonesCfg.zones[]
  PlaylistSlot slots[PLAYLIST_MAX];
};

// ---- демонстраційні пресети наборів (Cycle 03, zonePlaylistApplyPreset - zones.ino): редаговані після
// застосування, не прив'язані до форми гірлянди. Дані (не лише тип) - тут, а не в zones.ino: web.ino
// звертається до DEMO_PRESETS напряму (не через функцію), а в реальній збірці Arduino (конкатенація .ino
// файлів за абеткою) web.ino йде РАНІШЕ zones.ino - масив мусить бути видимий заздалегідь, типи не
// автопрототипуються (на відміну від функцій), на відміну від effectDescriptor()/plResolveOwn() вище.
struct DemoPreset {
  const char* name;
  byte mode;
  byte count;
  byte effectIds[PLAYLIST_MAX];
  byte durationsS[PLAYLIST_MAX];
};
#define DEMO_PRESET_COUNT 7
static const DemoPreset DEMO_PRESETS[DEMO_PRESET_COUNT] = {
  {"Універсальний", PL_MODE_SEQUENTIAL, 4, {0, ACTIVE_PALETTES * 2 + FX_CHASE, ACTIVE_PALETTES * 2 + FX_WAVE_Y, EXT2_BASE + FX2_COMET_DOWN}, {15, 15, 15, 15}},
  {"Спокійний", PL_MODE_SEQUENTIAL, 3, {ACTIVE_PALETTES * 2 + FX_BREATH, EXT2_BASE + FX2_PULSE, ACTIVE_PALETTES * 2 + FX_WAVE_Y}, {30, 30, 30}},
  {"Динамічний", PL_MODE_RANDOM, 4, {ACTIVE_PALETTES * 2 + FX_CHASE, EXT2_BASE + FX2_COMET_DOWN, EXT2_BASE + FX2_COMET_UP, ACTIVE_PALETTES * 2 + FX_WAVE_R}, {10, 10, 10, 10}},
  {"Святковий", PL_MODE_SEQUENTIAL, 4, {0, 1, ACTIVE_PALETTES * 2 + FX_CHASE, EXT2_BASE + FX2_COMET_DOWN}, {10, 10, 10, 10}},
  {"Зірка", PL_MODE_SEQUENTIAL, 2, {ACTIVE_PALETTES * 2 + FX_TWINKLE, EXT2_BASE + FX2_PULSE}, {20, 20}},
  {"Вогонь та тепло", PL_MODE_SEQUENTIAL, 3, {ACTIVE_PALETTES * 2 + FX_FIRE, FIRE2_EFF, 5}, {20, 20, 20}},
  {"Кольорові хвилі", PL_MODE_SEQUENTIAL, 3, {ACTIVE_PALETTES * 2 + FX_WAVE_Y, ACTIVE_PALETTES * 2 + FX_WAVE_R, EXT2_BASE + FX2_COMET_UP}, {15, 15, 15}},
};

// ---- зоны (zones.ino): независимые диапазоны пикселей на одном DATA-выходе, отдельный блок EEPROM в самом конце ----
// Блок добавлен последним в цепочке: у старых прошивок его нет, при первом чтении ключ не совпадёт и EEManager
// проинициализирует значения по умолчанию (mode=Global, count=0) - калибровка и остальные блоки не сдвигаются.
// ZONES_KEY сменён с 'a' на 'b' в Cycle 03 (появился Zone.pl - размер блока вырос): миграция старого формата
// (GyverTwink_v1.2.ino: zonesMigrateLegacyV2, запускается до EEzones.begin) переносит старые зоны в новый формат
// по РЕАЛЬНОМУ старому ключу 'a' на старом месте - сам EEManager этого не умеет (ключ не версионирует формат).
#define MAX_ZONES 20
#define ZONE_NAME_LEN 15
#define ZONES_KEY 'b'

#define ZONES_MODE_GLOBAL 0
#define ZONES_MODE_ZONES 1

// флаги зоны: бит 0 - включена, бит 1 - направление (реверс), бит 2 - использовать свой цвет вместо палитры
#define ZONE_FLAG_ENABLED 0x01
#define ZONE_FLAG_REVERSE 0x02
#define ZONE_FLAG_USE_COLOR 0x04

struct Zone {
  char name[ZONE_NAME_LEN + 1] = "";
  uint16_t start = 0;   // включительно, индекс прошивки (0-based)
  uint16_t end = 0;     // включительно
  byte effect = 0;
  byte bright = 255;
  byte speed = 150;
  byte scale = 50;
  byte order = ORDER_GRB;   // Cycle 02; Cycle 03в переносит реальный порядок вывода на PhysicalSegment - см. колонку в отчёте
  byte flags = ZONE_FLAG_ENABLED;
  byte colR = 255, colG = 255, colB = 255;
  Playlist pl;   // Cycle 03: список эффектов зоны (добавлено в конец - старые поля выше не двигаются)
};

struct ZonesCfg {
  byte mode = ZONES_MODE_GLOBAL;
  byte count = 0;   // сколько записей zones[] реально используется, 0..MAX_ZONES
  Zone zones[MAX_ZONES];
};
extern ZonesCfg zonesCfg;

inline bool zoneEnabled(const Zone& z) { return z.flags & ZONE_FLAG_ENABLED; }
inline bool zoneReverse(const Zone& z) { return z.flags & ZONE_FLAG_REVERSE; }
inline bool zoneUseColor(const Zone& z) { return z.flags & ZONE_FLAG_USE_COLOR; }

// ---- фізичні ділянки стрічки (Cycle 03в, segments.ino): порядок кольорів НЕ залежить від зони/ефекту -
// окремий EEPROM-блок, незалежний від ZonesCfg. MAX_SEGMENTS - окрема константа (не = MAX_ZONES, QA-аудит
// п.6): реальний приклад власника - кілька ділянок (4) на стрічці до 1000 LED, не 20 як зон. Розмір підібраний
// під бюджет EEPROM (точні числа - docs/AGENT3_EFFECTS_REPORT.md розділ "Фізичні ділянки"): sizeof(PhysicalSegment)=22,
// 12 ділянок + count + ключ = 266 Б, разом з уже зайнятими Cycle 03 (3719 Б) = 3985 Б <= EEPROM_SIZE.
#define SEG_NAME_LEN 15
#define MAX_SEGMENTS 12
#define SEGS_KEY 'a'   // перший і єдиний формат цього блоку - завжди новий блок, значення 'a' як і решта нових блоків

struct PhysicalSegment {
  char name[SEG_NAME_LEN + 1] = "";
  uint16_t startLed = 0;   // 0-based всередині прошивки (UI нумерує з 1)
  uint16_t endLed = 0;     // включно, 0-based
  byte order = ORDER_GRB;
};

struct SegmentsCfg {
  byte count = 0;
  PhysicalSegment segments[MAX_SEGMENTS];
};
extern SegmentsCfg segsCfg;

inline bool segRangeValid(uint16_t start, uint16_t end) { return start <= end && end < LED_MAX; }

// ---- майстер калібрування RGB (Cycle 03в, rgbwizard.ino): стан лише RAM, нічого в EEPROM до явного
// збереження. Тип тут (не в rgbwizard.ino) з тієї ж причини, що й EffectDescriptor/PlActive вище -
// GyverTwink_v1.2.ino (завжди компілюється першим) оголошує змінну `wiz` цього типу. ----
#define WIZ_STEP_IDLE 0
#define WIZ_STEP_CHANNEL 1
#define WIZ_STEP_CONFIRM 2

struct WizState {
  byte step = WIZ_STEP_IDLE;
  byte channel = 0;
  int16_t startLed = 0, endLed = 0;
  char name[SEG_NAME_LEN + 1] = "";
  byte answers[3] = {255, 255, 255};   // 255 - ще не отримано
  byte proposedOrder = ORDER_GRB;
};

// состояние анимации одной зоны (effects.ino): НЕ хранится в EEPROM, только фаза текущего показа
struct ZoneRuntime {
  uint16_t countP = 0;
  byte fadeCount = 0;
  byte prevEffect = 255;
  uint32_t linPhase = 0;       // лінійний акумулятор фази нових ефектів (FX2_*, Cycle 03) - окремо від countP
  byte plIdx = 0;               // поточний індекс кроку playlist (RAM, не EEPROM - після рестарту починає з 0)
  uint32_t plStepStartMs = 0;   // millis() початку поточного кроку playlist; 0 - ще не стартував
};
extern ZoneRuntime zoneRt[MAX_ZONES];
// тот же тип для Global - раньше countP/fadeCount/prevEffect были static-локальными в effectsRenderGlobal
// (effects.ino), из тестов их было не сбросить между TEST() - значение фазы "протекало" между тестами
extern ZoneRuntime globalRt;
