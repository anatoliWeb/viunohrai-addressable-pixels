// Майстер калібрування RGB (Cycle 03в): напівавтоматичне визначення порядку кольорових каналів для обраного
// діапазону LED. Використовує той самий рендер-цикл і ledsShow(), що й ledtest.ino - під час тесту каналів
// порядок для діапазону примусово RGB (bypassOrder, colorder.ino), щоб перевірка велась "в обхід поточного
// мапінгу" (design.md). Стан - лише RAM (як і крок playlist/тесту кольорів), нічого не пишеться в EEPROM до
// явного збереження.

#define WIZ_STEP_IDLE 0
#define WIZ_STEP_CHANNEL 1   // чекаємо відповідь про канал wizChannel (0..2)
#define WIZ_STEP_CONFIRM 2   // контрольний тест з новим мапінгом, чекаємо підтвердження

#define WIZ_ANS_RED 0
#define WIZ_ANS_GREEN 1
#define WIZ_ANS_BLUE 2
#define WIZ_ANS_NONE 3
#define WIZ_ANS_MULTI 4
#define WIZ_ANS_NONUNIFORM 5
#define WIZ_ANS_OTHER 6

#define WIZ_TIMEOUT_MS 120000UL   // бездіяльність на кроці WIZ_STEP_CHANNEL стільки - автоматичне скасування майстра

// struct WizState і глобальні wiz/wizBypassA.../wizConfirmA... оголошені в GyverTwink_v1.2.ino (не тут) -
// colorder.ino (colorOrderForLed) читає їх, а в реальній збірці Arduino (конкатенація .ino за абеткою)
// colorder.ino йде РАНІШЕ rgbwizard.ino - дані (не функції) мусять бути видимі заздалегідь, той самий прийом,
// що й diagMode/calibF у головному файлі.

bool wizStart(int16_t startLed, int16_t endLed, const char* name) {
  if (!segRangeValid(startLed, endLed)) return false;
  // перетин з ІНШОЮ (не точно такою самою, це повторна калібровка) ділянкою мусить відмовити вже тут, а не
  // мовчки провалитись лише на кроці підтвердження (wizConfirm -> segWrite) - баг, знайдений браузерними тестами.
  if (segOverlapsOtherThanExact(startLed, endLed)) return false;
  wiz = WizState();
  wiz.startLed = startLed;
  wiz.endLed = endLed;
  strncpy(wiz.name, name, SEG_NAME_LEN);
  wiz.name[SEG_NAME_LEN] = '\0';
  wiz.step = WIZ_STEP_CHANNEL;
  wiz.channel = 0;
  wizBypassA = startLed;
  wizBypassB = endLed + 1;
  wizLastCmdMs = millis();
  return true;
}

void wizCancel() {
  wiz.step = WIZ_STEP_IDLE;
  wizBypassA = wizBypassB = -1;
  wizConfirmA = wizConfirmB = -1;
  ledTestStop();
}

// викликати з loop() (як ledTestCheckTimeout) - без цього крок WIZ_STEP_CHANNEL не мав жодного тайм-ауту
// (майстер лишався "підвішеним" назавжди, захопивши bypass діапазону), а тайм-аут контрольного тесту
// (ledTestCheckTimeout зупиняв LEDTEST_MANUAL) не знімав wizConfirmA/B - тимчасовий порядок лишався увімкненим
// на діапазоні назавжди, без способу це скасувати через API (обидва - баги, знайдені браузерними тестами).
void wizCheckTimeout() {
  if (wiz.step == WIZ_STEP_IDLE) return;
  if (wiz.step == WIZ_STEP_CONFIRM) {
    if (ledTestMode == LEDTEST_OFF) wizCancel();   // контрольний тест завершився сам (тайм-аут чи інша причина)
    return;
  }
  if (millis() - wizLastCmdMs > WIZ_TIMEOUT_MS) wizCancel();
}

// один кадр активного каналу (WIZ_STEP_CHANNEL): суцільний R/G/B на діапазоні майстра, порядок примусово RGB
// (wizBypassA/B вище) - "в обхід поточного мапінгу" (design.md "Майстер калібрування RGB").
void wizRenderChannel() {
  for (int i = 0; i < cfg.ledAm; i++) leds[i] = CRGB();
  CRGB c = wiz.channel == 0 ? CRGB(255, 0, 0) : wiz.channel == 1 ? CRGB(0, 255, 0) : CRGB(0, 0, 255);
  int b = min((int)wiz.endLed + 1, (int)cfg.ledAm);
  for (int i = wiz.startLed; i < b; i++) leds[i] = c;
  ledsShow(ledTestBri());
}

// шукає перестановку в ORDER_PERM, що точно відповідає відповідям (p[k] = який канал видно на фізичному
// байті k) - якщо відповіді не утворюють перестановку {0,1,2} (суперечність, однаковий колір двічі) - не знайде
static int wizFindOrder(const byte* answers) {
  for (int o = 0; o < ORDER_COUNT; o++) {
    const byte* p = ORDER_PERM[o];
    if (p[0] == answers[0] && p[1] == answers[1] && p[2] == answers[2]) return o;
  }
  return -1;
}

// відповідь користувача на канал wiz.channel; повертає false при суперечності/неоднозначності (майстер
// переривається без збереження - спец. статуси WIZ_ANS_NONUNIFORM/NONE/MULTI/OTHER чи дублікат кольору)
bool wizAnswer(byte ans) {
  if (wiz.step != WIZ_STEP_CHANNEL) return false;
  wizLastCmdMs = millis();
  if (ans == WIZ_ANS_NONUNIFORM || ans == WIZ_ANS_NONE || ans == WIZ_ANS_MULTI || ans == WIZ_ANS_OTHER) {
    wizCancel();
    return false;
  }
  for (byte k = 0; k < wiz.channel; k++) {
    if (wiz.answers[k] == ans) { wizCancel(); return false; }   // той самий колір двічі - суперечність
  }
  wiz.answers[wiz.channel] = ans;
  wiz.channel++;
  if (wiz.channel < 3) return true;
  int order = wizFindOrder(wiz.answers);
  if (order < 0) { wizCancel(); return false; }   // теоретично недосяжно після перевірки дублікатів вище
  wiz.proposedOrder = order;
  wiz.step = WIZ_STEP_CONFIRM;
  wizBypassA = wizBypassB = -1;   // контрольний тест - вже РЕАЛЬНИЙ запропонований порядок, без обходу
  // контрольний тест: ділянка з ЗАПРОПОНОВАНИМ (ще не збереженим) порядком показує суцільний червоний. Поки
  // немає збереженого PhysicalSegment, тимчасово застосовуємо порядок через wizConfirmOrder (colorder.ino) -
  // та сама єдина точка перетворення кольору, лише з тимчасовим джерелом замість PhysicalSegment[].
  wizConfirmA = wiz.startLed;
  wizConfirmB = wiz.endLed + 1;
  wizConfirmOrder = wiz.proposedOrder;
  ledTestStartManual(LEDTEST_T_RANGE, wiz.startLed, wiz.endLed + 1, LEDTEST_C_RED);
  return true;
}

bool wizConfirm(bool ok) {
  if (wiz.step != WIZ_STEP_CONFIRM) return false;
  wizConfirmA = wizConfirmB = -1;
  ledTestStop();
  if (!ok) { wiz.step = WIZ_STEP_IDLE; return false; }
  PhysicalSegment s;
  strncpy(s.name, wiz.name, SEG_NAME_LEN);
  s.name[SEG_NAME_LEN] = '\0';
  s.startLed = wiz.startLed;
  s.endLed = wiz.endLed;
  s.order = wiz.proposedOrder;
  // якщо ділянка з ТОЧНО таким діапазоном уже існує (повторна калібровка) - редагувати саме її (новий порядок
  // замінює старий), а не намагатись створити нову: segWrite(-1,...) незмінно відмовляв би через перетин ділянки
  // сама з собою (баг, знайдений браузерними тестами - майстер не міг переписати наявну ділянку).
  int idx = segWrite(segFindExact(wiz.startLed, wiz.endLed), s);
  wiz.step = WIZ_STEP_IDLE;
  return idx >= 0;
}
