// Порядок цветов ленты (настройка в веб-интерфейсе, блок EEPROM colorOrder).
// FastLED собран с порядком RGB (LED_ORDER в главном скетче), а байты в нужном ленте порядке переставляем сами перед выводом
// и возвращаем после: эффекты, палитры и калибровка работают с обычными R, G, B.
// Поправка цвета TypicalLEDStrip у FastLED привязана к позиции байта (она компенсирует яркость излучателей), поэтому
// переставляем и её: каждая позиция получает поправку того канала, который в ней лежит.
//
// Cycle 03в: джерело порядку кольорів для ВИВОДУ - PhysicalSegment[] (segments.ino) за позицією пікселя,
// не Zone.order (Cycle 02, тепер недіюче поле - лишено у структурі заради сумісності EEPROM/API, див.
// docs/AGENT3_EFFECTS_REPORT.md "Що сталося з Zone.order"). Непокриті жодною ділянкою LED - глобальний
// colorOrder.order (запасний варіант, та сама поведінка, що й до появи сегментів). Перетворення - рівно
// один прохід на кадр, в обох режимах (Global і Zones) однаково: ledsShowZones() тепер лише делегує сюди.

static byte colorOrderIndex() {
  return colorOrder.order < ORDER_COUNT ? colorOrder.order : ORDER_GRB;   // мусор в EEPROM - порядок по умолчанию
}

// На ESP32-C3 FastLED 3.5.0 давав спалахи навіть на нерухомому кадрі, тому байти передає Adafruit NeoPixel.
// FastLED лишається для буфера, палітр і поправки кольору (getAdjustment).
#if defined(ARDUINO_ARCH_ESP32)
static Adafruit_NeoPixel neo(0, LED_PIN, NEO_RGB + NEO_KHZ800);

static void neoSend(const CRGB* src, const CRGB* solid, uint8_t bri) {
  static bool started = false;
  if (!started) {
    neo.begin();
    started = true;
  }
  int n = strip->size();
  if (neo.numPixels() != n) neo.updateLength(n);
  CRGB adj = strip->getAdjustment(bri);
  for (int i = 0; i < n; i++) {
    const CRGB& c = solid ? *solid : src[i];
    neo.setPixelColor(i, scale8(c.r, adj.r), scale8(c.g, adj.g), scale8(c.b, adj.b));
  }
  neo.show();
}

static void stripShow(uint8_t bri) { neoSend(leds, nullptr, bri); }
void stripShowColor(const CRGB& color, uint8_t bri) { neoSend(nullptr, &color, bri); }
#else
static void stripShow(uint8_t bri) { strip->showLeds(bri); }
void stripShowColor(const CRGB& color, uint8_t bri) { strip->showColor(color, bri); }
#endif

// применить порядок: поправка для FastLED (вызывать при старте и при смене порядка)
void colorOrderApply() {
  static const byte corr[3] = {0xFF, 0xB0, 0xF0};   // TypicalLEDStrip по каналам R, G, B
  const byte* p = ORDER_PERM[colorOrderIndex()];
  strip->setCorrection(CRGB(corr[p[0]], corr[p[1]], corr[p[2]]));
}

// чи є зараз тимчасове перевизначення порядку майстром калібрування (bypass каналу чи confirm-тест) - якщо
// так, швидкий шлях нижче (лише глобальний colorOrder) НЕ можна використовувати, навіть коли PhysicalSegment
// взагалі немає: інакше майстер без жодної збереженої ділянки показував би канал крізь глобальну перестановку
// замість чистого RGB "в обхід мапінгу", і визначав хибний порядок (знайдено браузерними тестами).
static bool colorOrderHasWizardOverride() {
  return wizBypassA < wizBypassB || wizConfirmA < wizConfirmB;
}

// порядок кольорів для конкретного LED: спершу тимчасові перевизначення майстра калібрування (rgbwizard.ino -
// bypass під час тесту каналу - примусово RGB; confirm під час контрольного тесту - запропонований порядок),
// потім PhysicalSegment, що покриває позицію, інакше глобальний colorOrder. Лінійний пошук по MAX_SEGMENTS=12
// ділянках - прийнятно (один прохід на кадр, не на LED окремо скрізь).
static byte colorOrderForLed(int i) {
  if (i >= wizBypassA && i < wizBypassB) return ORDER_RGB;
  if (i >= wizConfirmA && i < wizConfirmB) return wizConfirmOrder;
  for (byte s = 0; s < segsCfg.count; s++) {
    const PhysicalSegment& seg = segsCfg.segments[s];
    if (i >= (int)seg.startLed && i <= (int)seg.endLed) return seg.order < ORDER_COUNT ? seg.order : colorOrderIndex();
  }
  return colorOrderIndex();
}

// переставить байты диапазона [a,b) порядком o (0 - RGB, переставлять нечего)
static void colorOrderPermuteRange(int a, int b, byte o) {
  if (o == 0 || o >= ORDER_COUNT) return;
  const byte* p = ORDER_PERM[o];
  for (int i = a; i < b; i++) {
    byte v[3] = {leds[i].r, leds[i].g, leds[i].b};
    leds[i].r = v[p[0]];
    leds[i].g = v[p[1]];
    leds[i].b = v[p[2]];
  }
}

static void colorOrderRestoreRange(int a, int b, byte o) {
  if (o == 0 || o >= ORDER_COUNT) return;
  const byte* p = ORDER_PERM[o];
  for (int i = a; i < b; i++) {
    byte v[3] = {leds[i].r, leds[i].g, leds[i].b};
    byte w[3];
    for (byte k = 0; k < 3; k++) w[p[k]] = v[k];
    leds[i].r = w[0];
    leds[i].g = w[1];
    leds[i].b = w[2];
  }
}

// единственное место, откуда кадр уходит на ленту (вместо прямого strip->showLeds). Без жодної фізичної
// ділянки і без активного майстра - швидкий шлях (суцільний глобальний порядок, як і до Cycle 03в). Інакше -
// один прохід, що переставляє байти суміжними групами одного порядку (сегмент/оверрайд майстра/запасний
// глобальний між ними).
void ledsShow(uint8_t bri) {
  int n = strip->size();
  if (segsCfg.count == 0 && !colorOrderHasWizardOverride()) {
    byte o = colorOrderIndex();
    if (o == 0) { stripShow(bri); return; }
    colorOrderPermuteRange(0, n, o);
    stripShow(bri);
    colorOrderRestoreRange(0, n, o);
    return;
  }
  for (int i = 0; i < n;) {
    byte o = colorOrderForLed(i);
    int j = i + 1;
    while (j < n && colorOrderForLed(j) == o) j++;
    colorOrderPermuteRange(i, j, o);
    i = j;
  }
  stripShow(bri);
  for (int i = 0; i < n;) {
    byte o = colorOrderForLed(i);
    int j = i + 1;
    while (j < n && colorOrderForLed(j) == o) j++;
    colorOrderRestoreRange(i, j, o);
    i = j;
  }
}

// вывод кадра в режиме зон (Cycle 02). Cycle 03в: порядок кольорів для будь-якого пікселя визначається
// виключно PhysicalSegment[] (незалежно від зони/режиму Global чи Zones, segments.ino) - Zone.order більше
// не читається тут (недіюче поле, лишене у структурі заради сумісності EEPROM/API). Тому для виводу кадру
// Global і Zones тепер нічим не відрізняються - ledsShowZones лишений окремою функцією заради сумісності
// викликів (effects.ino), але повністю делегує в ledsShow().
void ledsShowZones(uint8_t bri) {
  ledsShow(bri);
}
