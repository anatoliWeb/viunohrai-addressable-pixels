// ---- новые эффекты (номера ACTIVE_PALETTES * 2 ... EFFECT_COUNT - 1) ----
// Общие настройки эффекта: scale - размер/плотность, speed - скорость (128 - стоп, меньше - в обратную сторону).
// Вся арифметика целочисленная: на ESP8266 float медленный, а кадр считается для сотен светодиодов.
// Ось Y направлена вниз, как в кадре камеры при калибровке.
// FX_* (индексы внутри EXT_EFFECTS), FIRE2_EFF и FX2_* (effects.ino, EXT_EFFECTS2) определены в types.h -
// там же определён EFFECT_COUNT, и zones.ino (DEMO_PRESETS) подключается раньше effects.ino (host_env.h).

// ---- реєстр ефектів (Cycle 03): стабільний ID (= effAt()) → категорія + маска параметрів для вебUI ----
// Яскравість і швидкість підтримують усі ефекти однаково (глобальна/зонна яскравість застосовується завжди
// поза цим рендерером) - біти нижче показують лише ЗМІСТ спільних полів scale/speed для конкретного ефекту
// (щоб вебUI показував «хвіст»/«щільність» замість загального «масштаб», де це доречно) і чи є напрямок/палітра.
// EFF_CAT_*/PARAM_*/struct EffectDescriptor - у types.h (генератор прототипів Arduino вставляє прототип
// effectDescriptor() на самому початку файла, ще до цього місця - тип мусить бути відомий заздалегідь).

// повна таблиця EFFECT_COUNT записів: id - це індекс (effAt()), не позиція у якомусь іншому масиві -
// додавання нового ефекту в кінець не змінює жоден з наявних рядків (вимога стабільних ID).
static const EffectDescriptor EFFECT_REGISTRY[EFFECT_COUNT] = {
  // 0..10: градієнт по 11 палітрах
  {EFF_CAT_GRADIENT, PARAM_BRIGHTNESS | PARAM_SPEED | PARAM_DIRECTION | PARAM_SCALE | PARAM_PALETTE},
  {EFF_CAT_GRADIENT, PARAM_BRIGHTNESS | PARAM_SPEED | PARAM_DIRECTION | PARAM_SCALE | PARAM_PALETTE},
  {EFF_CAT_GRADIENT, PARAM_BRIGHTNESS | PARAM_SPEED | PARAM_DIRECTION | PARAM_SCALE | PARAM_PALETTE},
  {EFF_CAT_GRADIENT, PARAM_BRIGHTNESS | PARAM_SPEED | PARAM_DIRECTION | PARAM_SCALE | PARAM_PALETTE},
  {EFF_CAT_GRADIENT, PARAM_BRIGHTNESS | PARAM_SPEED | PARAM_DIRECTION | PARAM_SCALE | PARAM_PALETTE},
  {EFF_CAT_GRADIENT, PARAM_BRIGHTNESS | PARAM_SPEED | PARAM_DIRECTION | PARAM_SCALE | PARAM_PALETTE},
  {EFF_CAT_GRADIENT, PARAM_BRIGHTNESS | PARAM_SPEED | PARAM_DIRECTION | PARAM_SCALE | PARAM_PALETTE},
  {EFF_CAT_GRADIENT, PARAM_BRIGHTNESS | PARAM_SPEED | PARAM_DIRECTION | PARAM_SCALE | PARAM_PALETTE},
  {EFF_CAT_GRADIENT, PARAM_BRIGHTNESS | PARAM_SPEED | PARAM_DIRECTION | PARAM_SCALE | PARAM_PALETTE},
  {EFF_CAT_GRADIENT, PARAM_BRIGHTNESS | PARAM_SPEED | PARAM_DIRECTION | PARAM_SCALE | PARAM_PALETTE},
  {EFF_CAT_GRADIENT, PARAM_BRIGHTNESS | PARAM_SPEED | PARAM_DIRECTION | PARAM_SCALE | PARAM_PALETTE},
  // 11..21: шум Перлина по тих самих 11 палітрах
  {EFF_CAT_NOISE, PARAM_BRIGHTNESS | PARAM_SPEED | PARAM_DIRECTION | PARAM_SCALE | PARAM_PALETTE},
  {EFF_CAT_NOISE, PARAM_BRIGHTNESS | PARAM_SPEED | PARAM_DIRECTION | PARAM_SCALE | PARAM_PALETTE},
  {EFF_CAT_NOISE, PARAM_BRIGHTNESS | PARAM_SPEED | PARAM_DIRECTION | PARAM_SCALE | PARAM_PALETTE},
  {EFF_CAT_NOISE, PARAM_BRIGHTNESS | PARAM_SPEED | PARAM_DIRECTION | PARAM_SCALE | PARAM_PALETTE},
  {EFF_CAT_NOISE, PARAM_BRIGHTNESS | PARAM_SPEED | PARAM_DIRECTION | PARAM_SCALE | PARAM_PALETTE},
  {EFF_CAT_NOISE, PARAM_BRIGHTNESS | PARAM_SPEED | PARAM_DIRECTION | PARAM_SCALE | PARAM_PALETTE},
  {EFF_CAT_NOISE, PARAM_BRIGHTNESS | PARAM_SPEED | PARAM_DIRECTION | PARAM_SCALE | PARAM_PALETTE},
  {EFF_CAT_NOISE, PARAM_BRIGHTNESS | PARAM_SPEED | PARAM_DIRECTION | PARAM_SCALE | PARAM_PALETTE},
  {EFF_CAT_NOISE, PARAM_BRIGHTNESS | PARAM_SPEED | PARAM_DIRECTION | PARAM_SCALE | PARAM_PALETTE},
  {EFF_CAT_NOISE, PARAM_BRIGHTNESS | PARAM_SPEED | PARAM_DIRECTION | PARAM_SCALE | PARAM_PALETTE},
  {EFF_CAT_NOISE, PARAM_BRIGHTNESS | PARAM_SPEED | PARAM_DIRECTION | PARAM_SCALE | PARAM_PALETTE},
  // 22 FX_TWINKLE: scale = щільність іскор, без напрямку (швидкість - лише темп згасання)
  {EFF_CAT_SPARKLE, PARAM_BRIGHTNESS | PARAM_SPEED | PARAM_DENSITY | PARAM_PALETTE},
  // 23 FX_CHASE
  {EFF_CAT_CHASE, PARAM_BRIGHTNESS | PARAM_SPEED | PARAM_DIRECTION | PARAM_SCALE | PARAM_PALETTE},
  // 24 FX_FIRE: колір рахується з температури, палітра не використовується
  {EFF_CAT_FIRE, PARAM_BRIGHTNESS | PARAM_SPEED | PARAM_DIRECTION | PARAM_SCALE},
  // 25 FX_BREATH
  {EFF_CAT_BREATH, PARAM_BRIGHTNESS | PARAM_SPEED | PARAM_SCALE | PARAM_PALETTE},
  // 26 FX_WAVE_Y, 27 FX_WAVE_R
  {EFF_CAT_WAVE, PARAM_BRIGHTNESS | PARAM_SPEED | PARAM_DIRECTION | PARAM_SCALE | PARAM_PALETTE},
  {EFF_CAT_WAVE, PARAM_BRIGHTNESS | PARAM_SPEED | PARAM_DIRECTION | PARAM_SCALE | PARAM_PALETTE},
  // 28 FIRE2_EFF: своя палітра шести рівнів жару (fire2.col), ще три параметри форми - свій API (web.ino), не paramsMask
  {EFF_CAT_FIRE, PARAM_BRIGHTNESS | PARAM_SPEED | PARAM_DIRECTION | PARAM_SCALE},
  // 29 FX2_PULSE: лінійна швидкість, без напрямку (Pixel Lab, trimWave8)
  {EFF_CAT_BREATH, PARAM_BRIGHTNESS | PARAM_SPEED | PARAM_PALETTE},
  // 30 FX2_COMET_DOWN: scale = довжина хвоста
  {EFF_CAT_COMET, PARAM_BRIGHTNESS | PARAM_SPEED | PARAM_DIRECTION | PARAM_TAIL | PARAM_PALETTE},
  // 31 FX2_COMET_UP
  {EFF_CAT_COMET, PARAM_BRIGHTNESS | PARAM_SPEED | PARAM_DIRECTION | PARAM_TAIL | PARAM_PALETTE},
  // 32 METEOR_EFF
  {EFF_CAT_COMET, PARAM_BRIGHTNESS | PARAM_SPEED | PARAM_DIRECTION | PARAM_TAIL | PARAM_PALETTE},
};

// метадані ефекту за стабільним ID; поза діапазоном (мусор) - перший рядок, щоб не падати
EffectDescriptor effectDescriptor(byte id) {
  return EFFECT_REGISTRY[id < EFFECT_COUNT ? id : 0];
}

// порог «жара» (см. FX_FIRE/FX_FIRE2 ниже). Попытка снизить его (владелец на плате видел тёмный огонь)
// отменена: настоящий inoise8 в тестах не подделать (хост-заглушка - линейная функция почти на весь
// диапазон 0..255, а не узкое распределение Perlin), поэтому новое число нечем подтвердить, а имеющийся
// тест на «колпак» (shape) при пониженном пороге стал ложно падать/проходить от случайного шума. Порог
// оставлен прежним; см. docs/DECISIONS.md 2026-12-20 - запасной порядок без калибровки (fxPos) и защита
// цвета от разрыва (fxTri) подтверждены тестами и применены, порог жара - нет.
#define FIRE_HEAT_BASE 200

// Зоны (Cycle 02): рендерер ниже (renderEffect) общий для Global и Zones (effectsRenderGlobal/effectsRenderZones),
// чтобы не дублировать сам алгоритм эффектов. Два тонких переключателя меняют его поведение на время одного рендера:
// fxMirror - направление зоны (отражение X, effXAt), fxOverridePal - свой цвет зоны вместо палитры (ColorFromPalette).
// RGB/GRB к этому отношения не имеет: порядок цветов остаётся только в colorder.ino.
static bool fxMirror = false;
static CRGBPalette16* fxOverridePal = nullptr;

// X-координата светодиода i с учётом направления зоны: при fxMirror зеркалится в пределах текущих границ mm
static byte effXAt(int i) {
  return fxMirror ? (byte)((int)mm.minX + mm.maxX - xy[i][0]) : xy[i][0];
}

// треугольная волна 0..255..0 и её сглаженный вариант (smoothstep)
static byte fxTri(byte x) {
  return x < 128 ? x * 2 : (255 - x) * 2;
}

static byte fxEase(byte x) {
  uint32_t t = fxTri(x);
  return t * t * (765 - 2 * t) / 65025;
}

static CRGB fxScale(CRGB c, byte k) {
  return CRGB((uint16_t)c.r * k >> 8, (uint16_t)c.g * k >> 8, (uint16_t)c.b * k >> 8);
}

// положение светодиода на карте, 0..255 в пределах границ; ny = 0 внизу (там, где Y больше).
// Без калибровки (mm.w==0 И mm.h==0 - все координаты совпадают, типичный случай для новой/непрокалиброванной
// установки) карта вырождена: без этой подмены nx и ny были бы одинаковыми у всех светодиодов, и все
// пространственные эффекты (бегущие огни, волны, огонь) превращались бы в синхронное мигание всей лентой разом
// (наблюдение владельца на плате). Подмена - положение светодиода по порядку в активном диапазоне [a,b):
// пространственные эффекты идут вдоль ленты, а не ждут калибровки.
static void fxPos(int i, int a, int b, int& nx, int& ny) {
  if (mm.w == 0 && mm.h == 0) {
    int ord = fxMirror ? (b - 1 - i) : (i - a);
    nx = ny = (b - a > 1) ? (int)((long)ord * 255 / (b - a - 1)) : 128;
    return;
  }
  nx = constrain((effXAt(i) - mm.minX) * 255 / max((int)mm.w, 1), 0, 255);
  ny = constrain((mm.maxY - xy[i][1]) * 255 / max((int)mm.h, 1), 0, 255);
}

// звёзды: кадр хранится в самом массиве leds, каждый кадр затухает и добавляются новые искры, в диапазоне [a,b).
// scale - сколько искр (плотность), speed - как быстро гаснут (поэтому направления нет)
static void fxTwinkleRange(int a, int b, byte scale, byte speed) {
  int n = b - a;
  uint16_t keep = 256 - (6 + speed / 8);
  for (int i = a; i < b; i++) {
    leds[i].r = leds[i].r * keep >> 8;
    leds[i].g = leds[i].g * keep >> 8;
    leds[i].b = leds[i].b * keep >> 8;
  }
  long want = (long)n * scale;   // искр за кадр: want / 10000, дробная часть - вероятностью
  int sparks = want / 10000;
  if (random(10000) < want % 10000) sparks++;
  for (int k = 0; k < sparks; k++) leds[a + random(n)] = ColorFromPalette(fxOverridePal ? *fxOverridePal : paletteArr[0], random(256), 255, LINEARBLEND);
}

// цвет «Огня v2» по жару 0..255: шесть уровней fire2.col равномерно по шкале, между ними линейный переход (целые числа)
static CRGB fire2Color(int heat) {
  int pos = constrain(heat, 0, 255) * (FIRE2_LEVELS - 1);
  int k = pos / 255, f = pos % 255;
  const byte* a = fire2.col[k];
  if (k >= FIRE2_LEVELS - 1) return CRGB(a[0], a[1], a[2]);
  const byte* b = fire2.col[k + 1];
  return CRGB(a[0] + ((int)b[0] - a[0]) * f / 255, a[1] + ((int)b[1] - a[1]) * f / 255, a[2] + ((int)b[2] - a[2]) * f / 255);
}

// цвет светодиода i для эффектов, которые считаются независимо по каждому светодиоду; [a,b) - активный
// диапазон (вся лента в Global, своя зона в Zones) - нужен для fxPos как запасной порядок без калибровки
static CRGB fxColor(byte e, int i, byte scale, uint16_t phase, int a, int b) {
  int nx, ny;
  fxPos(i, a, b, nx, ny);
  // «Бегущие огни»/«Дыхание»/обе волны читают именно ph (не phase целиком): вдвое грубее, чем прирастает
  // countP, поэтому мигают вдвое медленнее. Наблюдение владельца на плате - исходная скорость мелькала.
  // «Огонь»/«Огонь v2» ph не используют (берут полный phase как координату шума), их это не касается.
  byte ph = (byte)(phase >> 1);
  byte k = 1 + scale / 32;   // сколько волн укладывается на карту
  switch (e) {
    case FX_CHASE: {
      // «точки» бегут по диагонали: яркая только вершина волны, цвет плывёт по радуге
      byte d = (nx + ny) / 2;
      byte arg = d * k + ph;
      byte v = fxTri(arg);
      byte b = v > 160 ? (v - 160) * 255 / 95 : 0;
      // цвет через fxTri (как и яркость выше): без него индекс палитры мерно растёт и резко "перескакивает"
      // 255->0, а на палитрах без зацикленного конца (не все радужные) это выглядит как вспышка чужого
      // цвета (жалоба владельца на плате). fxTri отражает индекс вместо разрыва - цвет плавно идёт туда-обратно.
      return fxScale(ColorFromPalette(fxOverridePal ? *fxOverridePal : paletteArr[1], fxTri((byte)(d + (phase >> 2))), 255, LINEARBLEND), b);
    }
    case FX_FIRE: {
      // пламя поднимается вверх: шум движется навстречу росту Y, жара больше внизу, наверху гаснет.
      // По вертикали шум растянут втрое (языки пламени выше, как и должно быть у огня), а сдвиг по фазе втрое меньше,
      // так что скорость в единицах карты прежняя. Иначе при редких рядах (схема «спираль»: ряд на ячейку шума в 256 единиц)
      // узор между рядами сдвигается почти на целый период, и направление движения кажется случайным или обратным.
      // Сам временной шаг (phase целиком, без >>1 как у «ph») ещё и замедлен вчетверо (firePhase) - иначе на
      // каждом кадре шум успевает уйти слишком далеко и огонь выглядит как мигание, а не как живое пламя
      // (жалоба владельца: «огонь це блимання»).
      uint16_t firePhase = phase >> 2;
      int lift = 255 - ny;
      int noise = inoise8(effXAt(i) * scale / 10, xy[i][1] * scale / 30 + firePhase, 0);
      int heat = constrain(lift * 3 / 2 + noise - FIRE_HEAT_BASE, 0, 255);
      return CRGB(min(heat * 3, 255), heat > 85 ? min((heat - 85) * 3, 255) : 0, heat > 170 ? (heat - 170) * 3 : 0);
    }
    case FX_FIRE2: {
      // огонь v2: тот же плавный шум, что у «Огня» (включая замедление firePhase), три параметра формы и цвета уровней жара (fire2)
      uint16_t firePhase = phase >> 2;
      int lift = 255 - ny;
      int noise = inoise8(effXAt(i) * scale / 10, xy[i][1] * scale / 30 + firePhase, 0);
      int heat = lift * 3 / 2 + noise - FIRE_HEAT_BASE;
      // трепет: второй, более мелкий и быстрый шум, поверх плавного
      if (fire2.flicker) heat += (inoise8(effXAt(i) * scale / 5, xy[i][1] * scale / 15 + firePhase * 2, 77) - 128) * fire2.flicker >> 8;
      // колпак: к краям карты и к верху пламя гаснет сильнее
      if (fire2.shape) heat -= ((abs(nx - 128) * 2 * fire2.shape >> 8) * (ny + 64)) >> 8;
      heat = constrain(heat, 0, 255);
      CRGB c = fire2Color(heat);
      // искры: на каждом шаге времени (около 8 раз в секунду на средней скорости) светодиод над основанием вспыхивает с вероятностью до 3% (sparks = 255)
      if (fire2.sparks && ny > 40) {
        uint32_t h = (uint32_t)(i + 1) * 2654435761u ^ (uint32_t)(phase >> 4) * 2246822519u;
        h ^= h >> 15;
        h *= 2246822519u;
        h ^= h >> 13;
        if ((h & 0x1FFF) * 255 < (uint32_t)fire2.sparks * 8192u / 32) {
          const byte* sp = fire2.col[FIRE2_LEVELS - 1];   // искра - цвет самого горячего уровня
          c.r = max(c.r, sp[0]);
          c.g = max(c.g, sp[1]);
          c.b = max(c.b, sp[2]);
        }
      }
      return c;
    }
    case FX_BREATH: {
      // вся гирлянда «дышит» одним цветом, который медленно плывёт по палитре; scale сдвигает фазу по карте.
      // Вдвое медленнее общего ph (значит, вчетверо медленнее сырого phase) - иначе цикл вдох-выдох идёт так
      // быстро, что воспринимается не как дыхание, а как постоянное мигание (жалоба владельца на плате).
      byte breathPh = (byte)(phase >> 2);
      byte arg = breathPh + (nx + ny) / 2 * scale / 64;
      byte b = 30 + fxEase(arg) * 225 / 255;
      // цвет через fxTri - та же причина, что у «Бегущих огней» выше: без неё цвет резко "перескакивает"
      // на другой конец палитры при переполнении индекса (жалоба владельца: «дыхание мигает другим цветом»).
      // Цвет плывёт вчетверо медленнее яркости - то же соотношение, что было раньше (phase >> 4).
      return fxScale(ColorFromPalette(fxOverridePal ? *fxOverridePal : paletteArr[0], fxTri((byte)(phase >> 4)), 255, LINEARBLEND), b);
    }
    case FX_WAVE_Y: {
      byte v = fxEase(ny * k + ph);
      return fxScale(ColorFromPalette(fxOverridePal ? *fxOverridePal : paletteArr[3], v, 255, LINEARBLEND), 60 + v * 195 / 255);
    }
    default: {   // FX_WAVE_R: кольца расходятся от центра карты (расстояние - быстрое приближение без корня)
      int dx = abs(nx - 128), dy = abs(ny - 128);
      int r = min((max(dx, dy) + min(dx, dy) / 2) * 4 / 3, 255);
      byte v = fxEase(r * k - ph);
      return fxScale(ColorFromPalette(fxOverridePal ? *fxOverridePal : paletteArr[6], v, 255, LINEARBLEND), 60 + v * 195 / 255);
    }
  }
}

// пульс/дихання одним кольором палітри (не плаває, на відміну від FX_BREATH): трикутна хвиля яскравості
// (fxTri - той самий triwave8, що довів Pixel Lab на платі). Фаза - власний накопичувач linPhase, не countP.
static CRGB fxPulse(uint32_t linPhase) {
  return fxScale(ColorFromPalette(fxOverridePal ? *fxOverridePal : paletteArr[0], 128, 255, LINEARBLEND), fxTri((byte)(linPhase >> 8)));
}

// положення світлодіода на шляху метеора у форматі 8.8: 0 - старт (кінець стрічки або верх карти), speed < 128 - назад
static uint32_t fxMeteorPos(int i, int a, int b, byte speed) {
  uint32_t pos;
  if (mm.w == 0 && mm.h == 0) pos = (uint32_t)(fxMirror ? i - a : b - 1 - i) * 65536UL / (b - a);
  else {
    int nx, ny;
    fxPos(i, a, b, nx, ny);
    pos = (uint32_t)(255 - ny) << 8;
  }
  return speed < 128 ? 65535 - pos : pos;
}

static CRGB fxWhiten(CRGB c, int glow) {
  int white = glow * glow / 255;
  c.r += (255 - c.r) * white / 255;
  c.g += (255 - c.g) * white / 255;
  c.b += (255 - c.b) * white / 255;
  return c;
}

// метеор перефарбовує гірлянду: позаду кожної голови лишається його колір. 32 - два метеори по колу з веселкою;
// 30 (вниз) і 31 (вгору) - новий метеор кожні meteorCfg.interval секунд, кольори з налаштувань.
// Позиції у форматі 8.8, щоб на малій швидкості рух не йшов сходинками. speed < 128 - назад, scale - довжина хвоста.
static void fxMeteorRange(int a, int b, byte effectN, byte scale, byte speed, uint32_t& linPhase) {
  bool up = effectN == EXT2_BASE + FX2_COMET_UP;
  const MeteorCfg* own = effectN == METEOR_EFF ? nullptr : &meteorCfg[up];
  uint32_t velocity = max(abs((int)speed - 128), 1) * (own ? 32 : 8);
  if (speed != 128) linPhase += velocity;
  uint32_t spacing = 128UL << 8;
  if (own) spacing = velocity * (constrain(own->interval, 1, METEOR_INTERVAL_MAX) * 1000UL / 30);   // кадр - 30 мс
  const uint32_t tail = min((uint32_t)(16 + scale * 100 / 255) << 8, spacing);
  const byte colors = own ? min((int)own->count, METEOR_COLORS) : 0;
  for (int i = a; i < b; i++) {
    uint32_t pos = fxMeteorPos(i, a, b, speed);
    uint32_t passed = linPhase + spacing * 64 - (up ? 65535 - pos : pos);
    uint32_t behind = passed % spacing;
    uint32_t pass = passed / spacing;
    CRGB c;
    if (fxOverridePal) c = ColorFromPalette(*fxOverridePal, (pass & 1) ? 255 : 96, 255, LINEARBLEND);
    else if (colors) c = CRGB(own->col[pass % colors][0], own->col[pass % colors][1], own->col[pass % colors][2]);
    else c = ColorFromPalette(paletteArr[1], (byte)(pass * 96), 255, LINEARBLEND);
    int glow = behind < tail ? 255 - (int)(behind * 255 / tail) : 0;
    leds[i] = fxWhiten(fxScale(c, 170 + glow * 85 / 255), glow);
  }
}

// рендер одного кадра эффекта effectN в диапазон [a,b) буфера leds; countP/fadeCount/linPhase - фаза анимации
// и счётчик плавного перехода конкретного контекста (Global или своя зона), чтобы контексты не делили одно
// состояние. Общий для effectsRenderGlobal и effectsRenderZones: сам алгоритм эффектов существует в одном месте.
static void renderEffect(int a, int b, byte effectN, byte scale, byte speed, uint16_t& countP, byte& fadeCount, uint32_t& linPhase) {
  // новые эффекты Cycle 03 (effAt() >= EXT2_BASE): отдельный линейный накопитель фазы, не трогает countP/формулу
  // (speed-128)/10 ниже - по той же причине, что и остальной аудит скорости (design.md "Швидкість: урок з Pixel
  // Lab, не механічне перенесення"). FX2_PULSE использует прямую (0..255) формулу скорости как в Pixel Lab;
  // FX2_COMET_DOWN/FX2_COMET_UP - центрированную (speed<128 - назад), как и у прочих направленных эффектов прошивки.
  if (effectN == METEOR_EFF || effectN == EXT2_BASE + FX2_COMET_DOWN || effectN == EXT2_BASE + FX2_COMET_UP) {
    fxMeteorRange(a, b, effectN, scale, speed, linPhase);
    fadeCount = 0;
    return;
  }
  if (effectN >= EXT2_BASE) {   // FX2_PULSE: лінійна швидкість 0..255, як у Pixel Lab
    linPhase += speed;
    CRGB c = fxPulse(linPhase);
    for (int i = a; i < b; i++) leds[i] = fadeCount ? blend(leds[i], c, 40) : c;
    if (fadeCount) fadeCount--;
    return;
  }

  byte curPal = effectN;
  if (curPal >= ACTIVE_PALETTES) curPal -= ACTIVE_PALETTES;

  bool noMap = mm.w == 0 && mm.h == 0;   // без калібрування візерунок лягає вздовж стрічки, а не одним кольором
  int mmH = max((int)mm.h, 1);   // высота 0 (все лампы на одной линии) - деление на ноль
  bool ext = effectN >= ACTIVE_PALETTES * 2;
  if (ext && effectN - ACTIVE_PALETTES * 2 == FX_TWINKLE) fxTwinkleRange(a, b, scale, speed);
  else for (int i = a; i < b; i++) {
    if (ext) {
      CRGB c = fxColor(effectN - ACTIVE_PALETTES * 2, i, scale, countP, a, b);
      leds[i] = fadeCount ? blend(leds[i], c, 40) : c;   // плавная смена эффекта, как у остальных
      continue;
    }
    byte idx;
    int nx = 0, ny = 0;
    if (noMap) fxPos(i, a, b, nx, ny);

    if (effectN < ACTIVE_PALETTES) {
      // первые ACTIVE_PALETTES эффектов - градиент. fxTri - по той же причине, что у «Бегущих огней»/«Дыхания»:
      // при малом scale (или без калибровки по X/Y) offset по позиции мал, и почти вся лента пересекает
      // границу 255->0 одновременно - на нециклических палитрах (Sunset_Real_gp, warmGrad_gp, pinkGrad_gp
      // и т.п., первый и последний цвет разные) это выглядит как одновременная вспышка другим цветом.
      int offset = noMap ? nx * (128 + scale * 4) / 255 : ((mm.w * effXAt(i) / mmH) + xy[i][1]) * scale / 100;
      idx = fxTri((byte)(countP + offset));   // диагональный градиент
    } else {
      // следующие - перлин нойс: inoise8 сам по себе непрерывен (не индекс с переполнением), разрыва нет
      idx = inoise8((noMap ? nx : effXAt(i)) * scale / 10, (noMap ? 0 : xy[i][1]) * scale / 10, countP);
    }
    CRGB color = ColorFromPalette(fxOverridePal ? *fxOverridePal : paletteArr[curPal], idx, 255, LINEARBLEND);

    // плавная смена эффекта
    // меняется за 25 фреймов
    if (fadeCount) leds[i] = blend(leds[i], color, 40);
    else leds[i] = color;
  }
  if (fadeCount) fadeCount--;

  // Аудит розділу 5 (повний, Cycle 03): ціла трункація (speed-128)/10 давала "мертву зону" швидкості - будь-яке
  // speed у діапазоні [119,137] (не лише документований стоп 128) округлювалось до 0 і анімація повністю
  // завмирала, хоча мала б просто дуже повільно повзти. Торкається всіх ефектів 0..28 (ця ж формула, одне
  // місце коду - спільний renderEffect). Виправлення: той самий крок /10 для всього, що поза [119,137]
  // (жодна наявна поведінка не змінюється), але для 118 значень лишень РІВНО 128 лишається стопом (документована
  // поведінка), решта дає мінімум ±1/кадр - бачимий рух замість завмирання. FX2_* (29-31) не зачіпає - вони
  // не використовують countP (свій linPhase, лінійна формула, без цієї проблеми за конструкцією).
  int16_t d = (int16_t)speed - 128;
  int16_t step = d / 10;
  if (d != 0 && step == 0) step = (d > 0) ? 1 : -1;
  countP += step;
}

// Global: один эффект на весь активный диапазон [0, cfg.ledAm) - чинная поведінка до появления зон.
// Состояние (countP/prevEff/fadeCount) - статические локальные, как в прошивке 1.4, не часть EEPROM.
static void effectsRenderGlobal() {
  byte thisEffect;
  if (forceTmr.state()) thisEffect = forceEff;
  else thisEffect = curEff;

  // эффект сменился
  if (globalRt.prevEffect != curEff) {
    globalRt.prevEffect = curEff;
    globalRt.fadeCount = 25;
  }

  byte scale = effAt(thisEffect).scale;
  byte speed = effAt(thisEffect).speed;
  fxMirror = false;
  fxOverridePal = nullptr;
  renderEffect(0, cfg.ledAm, thisEffect, scale, speed, globalRt.countP, globalRt.fadeCount, globalRt.linPhase);
}

// ---- playlist (Cycle 03): результат одного кроку для контексту (зони) - що саме показувати зараз ----
// struct PlActive - у types.h (та сама причина, що й у EffectDescriptor вище: прототип plResolveOwn()).

// неблокуюче просування кроку SEQUENTIAL/RANDOM у часі (раз на кадр); SYNC/INHERIT/OFF/SINGLE свій таймер
// не ведуть (SYNC читає чужий rt, решта не перемикаються автоматично) - викликається лише для них викликачем.
static void plAdvanceTimer(const Playlist& pl, ZoneRuntime& rt) {
  if (pl.count == 0) return;
  if (rt.plIdx >= pl.count) rt.plIdx = 0;
  uint32_t now = millis();
  if (rt.plStepStartMs == 0) { rt.plStepStartMs = now; return; }   // перший кадр цього кроку - лише стартуємо таймер
  const PlaylistSlot& cur = pl.slots[rt.plIdx];
  if (cur.durationS == 0) return;   // 0 - нескінченно, не перемикати автоматично
  if (now - rt.plStepStartMs < (uint32_t)cur.durationS * 1000UL) return;
  rt.plStepStartMs = now;
  if (pl.mode == PL_MODE_RANDOM && pl.count > 1) {
    byte next;
    do { next = random(pl.count); } while (next == rt.plIdx);
    rt.plIdx = next;
  } else {   // SEQUENTIAL (і запасний варіант для інших режимів, якщо раптом викликано помилково)
    rt.plIdx = (rt.plIdx + 1) % pl.count;
  }
}

// визначає, що саме рендерити для зони z (playlist-режим + перевизначення слоту); rt - рантайм САМЕ цієї зони.
// SYNC/INHERIT тут НЕ обробляються (потребують результату інших зон - розв'язуються у effectsRenderZones
// двопрохідно, щоб уникнути рекурсії і ланцюжків посилань одна на одну).
static PlActive plResolveOwn(const Zone& z, ZoneRuntime& rt) {
  PlActive r{z.effect, z.scale, z.speed, z.bright, zoneUseColor(z), z.colR, z.colG, z.colB, zoneReverse(z)};
  const Playlist& pl = z.pl;
  if (pl.mode == PL_MODE_OFF) { r.bright = 0; return r; }
  if (pl.mode == PL_MODE_SINGLE) {
    if (pl.count >= 1) {
      const PlaylistSlot& s = pl.slots[0];
      r.effectId = s.effectId;
      if (s.ovFlags & OV_BRIGHT) r.bright = s.ovBright;
      if (s.ovFlags & OV_SPEED) r.speed = s.ovSpeed;
      if (s.ovFlags & OV_SCALE) r.scale = s.ovScale;
      if (s.ovFlags & OV_COLOR) { r.useColor = true; r.colR = s.ovColR; r.colG = s.ovColG; r.colB = s.ovColB; }
      if (s.ovFlags & OV_DIRECTION) r.reverse = !s.ovDirection;
    }
    return r;   // count==0 - старый формат Cycle 02, z.effect уже в r
  }
  if (pl.mode != PL_MODE_SEQUENTIAL && pl.mode != PL_MODE_RANDOM) return r;   // INHERIT/SYNC - не тут
  if (pl.count == 0) { r.bright = 0; return r; }   // список порожній - показувати нічого (щоб не "залипнути" на z.effect)
  plAdvanceTimer(pl, rt);
  const PlaylistSlot& s = pl.slots[rt.plIdx < pl.count ? rt.plIdx : 0];
  r.effectId = s.effectId;
  if (s.ovFlags & OV_BRIGHT) r.bright = s.ovBright;
  if (s.ovFlags & OV_SPEED) r.speed = s.ovSpeed;
  if (s.ovFlags & OV_SCALE) r.scale = s.ovScale;
  if (s.ovFlags & OV_COLOR) { r.useColor = true; r.colR = s.ovColR; r.colG = s.ovColG; r.colB = s.ovColB; }
  if (s.ovFlags & OV_DIRECTION) r.reverse = !s.ovDirection;
  return r;
}

// Zones: каждая увключенная зона рендерится своим эффектом в свой диапазон, со своей фазой анимации (zoneRt),
// своими локальными границами калибровки (xy только этой зоны) и своей яркостью; промежутки и выключенные зоны
// остаются чёрными (не "залипают" со старым кадром). Порядок цветов по зоне - в colorder.ino (ledsShowZones).
static void effectsRenderZones() {
  for (int i = 0; i < cfg.ledAm; i++) leds[i] = CRGB();
  MM savedMm = mm;
  CRGBPalette16 overridePal;

  // playlist (Cycle 03): два проходи без рекурсії. Перший - зони з "власним" режимом (SINGLE/SEQUENTIAL/RANDOM/
  // OFF), які нічого не беруть у інших зон. Другий - INHERIT/SYNC, що посилаються на зону refZone з ПЕРШОГО
  // проходу (посилання на іншу INHERIT/SYNC зону не підтримується - такий ланцюжок падає назад до власних
  // параметрів зони, щоб уникнути рекурсії; задокументовано в звіті як відома межа).
  PlActive active[MAX_ZONES];
  bool resolved[MAX_ZONES] = {false};
  for (int zi = 0; zi < zonesCfg.count; zi++) {
    Zone& z = zonesCfg.zones[zi];
    if (z.pl.mode == PL_MODE_INHERIT || z.pl.mode == PL_MODE_SYNC) continue;
    active[zi] = plResolveOwn(z, zoneRt[zi]);
    resolved[zi] = true;
  }
  for (int zi = 0; zi < zonesCfg.count; zi++) {
    Zone& z = zonesCfg.zones[zi];
    if (z.pl.mode != PL_MODE_INHERIT && z.pl.mode != PL_MODE_SYNC) continue;
    int target = z.pl.refZone;
    bool ok = target >= 0 && target < zonesCfg.count && target != zi && resolved[target];
    if (z.pl.mode == PL_MODE_INHERIT) {
      active[zi] = ok ? active[target] : plResolveOwn(z, zoneRt[zi]);   // нема на що посилатись - власні параметри
    } else {   // PL_MODE_SYNC: крок цілі (якщо вона реально його веде), власний список ефектів і параметри зони z
      PlActive r{z.effect, z.scale, z.speed, z.bright, zoneUseColor(z), z.colR, z.colG, z.colB, zoneReverse(z)};
      if (z.pl.count > 0) {
        // ціль веде власний крок лише в SEQUENTIAL/RANDOM; якщо ціль недійсна чи сама в OFF/SINGLE/INHERIT/SYNC
        // (нема чого транслювати) - зона в SYNC не зупиняється і не лишається порожньою (виправлення QA-аудиту),
        // а йде за власним розкладом так само, як SEQUENTIAL (plAdvanceTimer сам обирає послідовний крок для
        // будь-якого режиму, крім RANDOM - тут pl.mode==SYNC, тож спрацює саме послідовна гілка).
        bool targetHasStep = ok && (zonesCfg.zones[target].pl.mode == PL_MODE_SEQUENTIAL || zonesCfg.zones[target].pl.mode == PL_MODE_RANDOM) && zonesCfg.zones[target].pl.count > 0;
        byte idx;
        if (targetHasStep) idx = zoneRt[target].plIdx % z.pl.count;
        else { plAdvanceTimer(z.pl, zoneRt[zi]); idx = zoneRt[zi].plIdx < z.pl.count ? zoneRt[zi].plIdx : 0; }
        const PlaylistSlot& s = z.pl.slots[idx];
        r.effectId = s.effectId;
        if (s.ovFlags & OV_BRIGHT) r.bright = s.ovBright;
        if (s.ovFlags & OV_SPEED) r.speed = s.ovSpeed;
        if (s.ovFlags & OV_SCALE) r.scale = s.ovScale;
        if (s.ovFlags & OV_COLOR) { r.useColor = true; r.colR = s.ovColR; r.colG = s.ovColG; r.colB = s.ovColB; }
        if (s.ovFlags & OV_DIRECTION) r.reverse = !s.ovDirection;
      }
      active[zi] = r;
    }
    resolved[zi] = true;
  }

  for (int zi = 0; zi < zonesCfg.count; zi++) {
    Zone& z = zonesCfg.zones[zi];
    if (!zoneEnabled(z)) continue;
    int a = z.start;
    int b = min((int)z.end + 1, (int)cfg.ledAm);
    if (a >= b) continue;
    const PlActive& pa = active[zi];
    if (z.pl.mode == PL_MODE_OFF) continue;   // чорна (буфер вже залитий нулями вище)

    // локальные границы калибровки - только по пикселям этой зоны, не всей карты
    MM local;
    local.minX = 255; local.maxX = 0; local.minY = 255; local.maxY = 0;
    for (int i = a; i < b; i++) {
      local.minX = min(local.minX, xy[i][0]);
      local.maxX = max(local.maxX, xy[i][0]);
      local.minY = min(local.minY, xy[i][1]);
      local.maxY = max(local.maxY, xy[i][1]);
    }
    local.w = local.maxX - local.minX;
    local.h = local.maxY - local.minY;
    mm = local;

    fxMirror = pa.reverse;
    if (pa.useColor) {
      overridePal = CRGBPalette16(CRGB::Black, CRGB(pa.colR, pa.colG, pa.colB));
      fxOverridePal = &overridePal;
    } else {
      fxOverridePal = nullptr;
    }

    ZoneRuntime& rt = zoneRt[zi];
    if (rt.prevEffect != pa.effectId) {
      rt.prevEffect = pa.effectId;
      rt.fadeCount = 25;
    }
    renderEffect(a, b, pa.effectId, pa.scale, pa.speed, rt.countP, rt.fadeCount, rt.linPhase);
    if (pa.bright < 255) for (int i = a; i < b; i++) leds[i] = fxScale(leds[i], pa.bright);
  }

  mm = savedMm;
  fxMirror = false;
  fxOverridePal = nullptr;
}

void effects() {
  static Timer effTmr(30);
  if (effTmr.ready()) {
    if (zonesCfg.mode == ZONES_MODE_ZONES) effectsRenderZones();   // даже без зон: гасит буфер, не рисует Global
    else effectsRenderGlobal();
    ledsShowZones(limitedBright(cfg.bright));
  }
}
