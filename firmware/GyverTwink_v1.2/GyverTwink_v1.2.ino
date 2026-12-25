/*
  Скетч к проекту "GyverTwink"
  - Страница проекта (схемы, описания): https://alexgyver.ru/gyvertwink/
  - Исходники на GitHub: https://github.com/AlexGyver/GyverTwink
  Проблемы с загрузкой? Читай гайд для новичков: https://alexgyver.ru/arduino-first/
  AlexGyver, AlexGyver Technologies, 2021
*/

/*
  1.1 - исправлена калибровка больше 255 светодиодов
  1.2 - исправлена ошибка с калибровкой
  1.3 - веб-интерфейс (gyvertwink.local): управление, эффекты, сцены, калибровка по видео, редактор координат, обновление по WiFi;
        проверка входных данных UDP, подтверждение команд (ACK), ограничение тока, пароль точки доступа
*/

/*
  Мигает синим - открыт портал
  Мигает жёлтым - подключаемся к точке
  Мигнул зелёным - подключился к точке
  Мигнул красным - ошибка подключения к точке
  Мигнул розовым - создал точку
*/

// ================ НАСТРОЙКИ ================
#include "platform_config.h"

#define BTN_PIN GT_BUTTON_PIN
#define BTN_TOUCH 0     // 1 - сенсорная кнопка, 0 - нет

#define LED_PIN GT_LED_PIN
#define LED_TYPE WS2812 // чип ленты
#define LED_ORDER RGB   // порядок байт у FastLED не меняем: порядок цветов ленты - настройка в вебе (colorder.ino), по умолчанию GRB
#define LED_MAX 1000    // макс. светодиодов (не меньше XY_BASE, см. types.h)
#define EEPROM_SIZE 4050   // размер EEPROM (ограничение ESP8266 - 4096); хватает ли его блокам, проверяет static_assert ниже.
                           // Поднят с 2560 в Cycle 02 (блок зон), с 3200 в Cycle 03 (Zone.pl - playlist, effsX2),
                           // с 4000 в Cycle 03в (SegmentsCfg - MAX_SEGMENTS=12 физических участков, segments.ino).

#define FW_VERSION "1.4"   // версия прошивки (показывается в веб-интерфейсе)

// ограничение тока ленты: яркость автоматически снижается, чтобы не перегрузить блок питания
#define POWER_LIMIT_MA 0  // лимит по умолчанию в мА, 0 - выключен (меняется из приложения/по UDP)
#define POWER_VOLTS 5     // напряжение питания ленты

// имя точки в режиме AP
#define GT_AP_SSID "GyverTwink"
// пароль по умолчанию: используется, только если пароль не задан в портале настройки
// (старые установки и выход из портала без выбора). Рекомендуется задавать свой в портале: Access Point
#define GT_AP_PASS "12345678"
//#define DEBUG_SERIAL_GT   // раскомментируй, чтобы включить отладку

// ================== LIBS ==================
#include <time.h>
#include <sys/time.h>
#include <WiFiUdp.h>
#include <LittleFS.h>
#if defined(ESP8266)
#include <Updater.h>
#elif defined(ESP32)
#include <Update.h>
#endif
#include <SimplePortal.h>
#include <FastLED.h>
#include <EEManager.h>
#include <EncButton.h>
#include "palettes.h"
#include "Timer.h"
#include "types.h"
#include "web_page.h"

// ================== OBJECTS ==================
GTWebServer webServer(80);
WiFiUDP udp;
EEManager EEwifi(portalCfg);
CRGB leds[LED_MAX];
CLEDController *strip;
EncButton<EB_TICK, BTN_PIN> btn(GT_BUTTON_MODE);
IPAddress myIP;

// ================== EEPROM BLOCKS ==================
Cfg cfg;
EEManager EEcfg(cfg);

// координаты: один массив в ОЗУ, в EEPROM два блока (первые XY_BASE светодиодов и остальные, блок EExyHi лежит в конце памяти)
byte xy[LED_MAX][2];
EEManager EExy(*(byte (*)[XY_BASE][2])xy);
EEManager EExyHi(*(byte (*)[LED_MAX - XY_BASE][2])&xy[XY_BASE]);

MM mm;
EEManager EEmm(mm);

Pwr pwr;
EEManager EEpwr(pwr);

Effects effs[ACTIVE_PALETTES * 2];
EEManager EEeff(effs);

// новые эффекты (с номера ACTIVE_PALETTES * 2): отдельный блок в конце EEPROM, чтобы не сдвигать остальные
Effects effsX[EXT_EFFECTS];
EEManager EEfx(effsX);

// новые эффекты Cycle 03 (FX2_PULSE/FX2_COMET_DOWN/FX2_COMET_UP, effects.ino): свой блок, effsX выше не растёт
Effects effsX2[EXT_EFFECTS2];
EEManager EEfx2(effsX2);

// расписание (schedule.ino): тоже отдельный блок в конце
Sched sched;
EEManager EEsched(sched);

// защита токеном (guard.ino): тоже отдельный блок в конце
Guard guard;
EEManager EEguard(guard);

// настройки «Огня v2» (effects.ino): самый последний блок
Fire2 fire2;
EEManager EEfire2(fire2);

// все блоки EEPROM (15 штук, у каждого ещё байт-ключ) должны помещаться в EEPROM_SIZE; XY_BASE и LED_MAX связаны блоком координат.
// Точный размер посчитан компилятором хост-тестов: 3705 Б (Cycle 03, MAX_ZONES=20, PLAYLIST_MAX=4) +
// sizeof(SegmentsCfg)=265 Б (Cycle 03в, MAX_SEGMENTS=12) = 3970 Б данных + 15 байт ключей = 3985 Б -
// запас 65 Б до EEPROM_SIZE=4050 и 46 Б от EEPROM_SIZE до жёсткого предела ESP8266 (EEPROM.length() <= 4096,
// проверено вторым static_assert ниже). Увеличение PLAYLIST_MAX/MAX_ZONES/MAX_SEGMENTS требует пересчёта.
static_assert(LED_MAX >= XY_BASE, "LED_MAX не может быть меньше XY_BASE");
static_assert(sizeof(PortalCfg) + sizeof(Cfg) + sizeof(effs) + sizeof(MM) + sizeof(byte[XY_BASE][2]) + sizeof(Pwr) + sizeof(effsX) + sizeof(Sched) +
                  sizeof(Guard) + sizeof(Fire2) + sizeof(byte[LED_MAX - XY_BASE][2]) + sizeof(ColorOrder) + sizeof(ZonesCfg) + sizeof(effsX2) +
                  sizeof(SegmentsCfg) + sizeof(meteorFx) + sizeof(meteorCfg) + 17 <= EEPROM_SIZE,
              "блоки EEPROM не помещаются в EEPROM_SIZE");
#if defined(ESP8266)
static_assert(EEPROM_SIZE <= 4096, "ESP8266: EEPROM.length() аппаратно ограничен 4096 байт (emulated EEPROM в flash)");
#endif

// порядок цветов ленты (colorder.ino): тоже отдельный блок в конце
ColorOrder colorOrder;
EEManager EEcolor(colorOrder);

// зоны (zones.ino): самый последний блок, чтобы у прошивок без зон калибровка и остальные блоки не сдвигались
ZonesCfg zonesCfg;
EEManager EEzones(zonesCfg);
ZoneRuntime zoneRt[MAX_ZONES];   // фаза анимации каждой зоны; в EEPROM не хранится
ZoneRuntime globalRt;   // фаза анимации Global-режима (effects.ino: effectsRenderGlobal)

// физические участки ленты (Cycle 03в, segments.ino): независимый блок, НЕ внутри ZonesCfg (QA-аудит п.1 -
// порядок цветов не параметр зоны/playlist). SEGS_KEY постоянный ('a') - это первый и единственный формат блока.
SegmentsCfg segsCfg;
EEManager EEsegs(segsCfg);

// метеор-заливка (effects.ino): блок після всіх інших, щоб наявні не зсувались
Effects meteorFx = meteorDefaults();
EEManager EEmeteor(meteorFx);
MeteorCfg meteorCfg[2];
EEManager EEmeteorCfg(meteorCfg);

// ================== MISC DATA ==================
Timer forceTmr(30000, false);
Timer switchTmr(0, false);
Timer offTmr(60000, false);
Timer hlTmr(60000, false);   // автоматическое выключение подсветки светодиода из редактора координат
Timer otaTmr(300000, false);   // окно обновления прошивки по WiFi (ota.ino)
bool calibF = false;
bool otaBusy = false;   // идёт запись прошивки (ota.ino): эффекты отключены
// diag.ino (диагностика вывода на ленту): объявлены здесь по той же причине, что calibF/otaBusy выше -
// нужны в loop(), а вкладки склеиваются после него.
byte diagMode = 0;   // 0 = DIAG_OFF (определено в diag.ino, который склеивается после этого файла)
uint16_t diagPeriodMs = 30;        // период кадра для режимов 1-5 и 7 (мс); не используется в DIAG_ONE_FRAME
bool diagOneFrameDone = false;     // DIAG_ONE_FRAME: кадр уже ушёл один раз
uint32_t diagWifiOffUntil = 0;     // millis(), когда вернуть Wi-Fi после wifioff=N; 0 - не выключали
byte curEff = 0;
byte forceEff = 0;
int zoneHlIdx = -1;   // какая зона сейчас подсвечена редактором (zones.ino), -1 - никакая

// ledtest.ino (безпечний тест кольорів ділянок, Cycle 03в): оголошено тут з тієї ж причини, що й diag-змінні
// вище - потрібні в loop(), а вкладки склеиваются після нього.
byte ledTestMode = 0;         // 0 = LEDTEST_OFF (визначено в ledtest.ino)
byte ledTestTargetType = 0;   // 0 ALL, 1 SEGMENT, 2 LED (LEDTEST_T_*)
int16_t ledTestA = 0, ledTestB = 0;   // параметри цілі: SEGMENT - індекс; LED - номер; ALT - два індекси сегментів
byte ledTestColor = 3;        // поточний ручний/автоматичний колір (LEDTEST_C_*), за замовчуванням White
byte ledTestBrightPct = 10;   // яскравість тесту, % від обмеження потужності, за замовчуванням 10%
uint16_t ledTestStepMs = 1000;   // тривалість кроку автоматичної послідовності, мс
bool ledTestPaused = false;
uint32_t ledTestLastCmdMs = 0;   // millis() останньої команди клієнта - для тайм-ауту відновлення

// rgbwizard.ino (майстер калібрування RGB, Cycle 03в): оголошено тут з тієї ж причини, що й ledTestMode вище.
WizState wiz;
int wizBypassA = -1, wizBypassB = -1;     // діапазон з примусовим RGB (крок WIZ_STEP_CHANNEL) - "в обхід мапінгу"
int wizConfirmA = -1, wizConfirmB = -1;   // діапазон з ЗАПРОПОНОВАНИМ порядком (крок WIZ_STEP_CONFIRM, контрольний тест)
byte wizConfirmOrder = ORDER_GRB;
uint32_t wizLastCmdMs = 0;   // millis() останньої команди на кроці WIZ_STEP_CHANNEL - для тайм-ауту (wizCheckTimeout)

#ifdef DEBUG_SERIAL_GT
#define DEBUGLN(x) Serial.println(x)
#define DEBUG(x) Serial.print(x)
#else
#define DEBUGLN(x)
#define DEBUG(x)
#endif

// ================== SETUP ==================
void setup() {
#ifdef DEBUG_SERIAL_GT
  Serial.begin(115200);
  DEBUGLN();
#endif
  delay(200);
  if (BTN_TOUCH) btn.setButtonLevel(HIGH);
  startStrip();
  EEPROM.begin(EEPROM_SIZE);

  // если это первый запуск или щелчок по кнопке, открываем портал
  if (EEwifi.begin(0, 'a') || checkButton()) portalRoutine();

  // создаём точку или подключаемся к AP
  // в режиме AP с пустым SSID поле pass хранит пароль точки, заданный в портале
  bool apPass = portalCfg.mode == WIFI_AP && portalCfg.SSID[0] == '\0';
  if (portalCfg.mode == WIFI_AP || (portalCfg.mode == WIFI_STA && portalCfg.SSID[0] == '\0')) setupAP(apPass);
  else setupSTA();
  DEBUGLN(myIP);

  EEcfg.begin(EEwifi.nextAddr(), 'a');
  EEeff.begin(EEcfg.nextAddr(), 'a');
  // ключ этих двух блоков всегда (uint8_t)XY_BASE = 244, как раньше при LED_MAX = 500: от LED_MAX он зависеть не должен
  EEmm.begin(EEeff.nextAddr(), (uint8_t)XY_BASE);
  EExy.begin(EEmm.nextAddr(), (uint8_t)XY_BASE);
  EEpwr.begin(EExy.nextAddr(), 'a');
  fxDefaults(effsX);   // значения по умолчанию, если блока ещё нет (прочитанный из EEPROM их заменит)
  EEfx.begin(EEpwr.nextAddr(), 'a');
  EEsched.begin(EEfx.nextAddr(), 'a');
  EEguard.begin(EEsched.nextAddr(), 'a');
  fire2Defaults(fire2);   // значения по умолчанию, если блока ещё нет
  EEfire2.begin(EEguard.nextAddr(), 'a');
  EExyHi.begin(EEfire2.nextAddr(), (uint8_t)(LED_MAX - XY_BASE));   // координаты светодиодов после XY_BASE-го
  EEcolor.begin(EExyHi.nextAddr(), 'a');   // порядок цветов ленты
  // зоны: последний блок. Cycle 03 увеличил Zone (добавлен playlist) - ключ сменён на ZONES_KEY ('b'), чтобы
  // EEManager не спутал старый (Cycle 02) блок с новым по совпадению байта; миграция читает старый блок
  // вручную ДО begin() (иначе begin() сама перепишет его дефолтами, увидев несовпадение по новому ключу).
  zonesMigrateLegacyV2(EEcolor.nextAddr());
  EEzones.begin(EEcolor.nextAddr(), ZONES_KEY);
  zonesSanitize();
  fxDefaults2(effsX2);   // значения по умолчанию Cycle 03, если блока ещё нет
  EEfx2.begin(EEzones.nextAddr(), 'a');
  // физические участки (Cycle 03в): если блок только что создан дефолтным (begin() вернул 1, ключа раньше
  // не было вовсе) - перенести Zone.order существующих зон Cycle 02 в равноценные PhysicalSegment (QA-аудит
  // п.5, segsMigrateFromZones), чтобы фактический цвет на уже работающей гирлянде не изменился молча.
  bool segsFresh = EEsegs.begin(EEfx2.nextAddr(), SEGS_KEY);
  segsSanitize();
  if (segsFresh) segsMigrateFromZones();
  EEmeteor.begin(EEsegs.nextAddr(), 'a');
  EEmeteorCfg.begin(EEmeteor.nextAddr(), 'a');
  colorOrderApply();
  guard.token[TOKEN_MAX] = '\0';   // защита от мусора в EEPROM

  cfg.ledAm = constrain(cfg.ledAm, 1, LED_MAX);   // защита от мусора в епром
  recalcBounds();   // збережені межі можуть не відповідати координатам (без калібрування там лишалося 255x255)
  switchTmr.setPrd(cfg.prdCh * 60000ul);
  offTmr.setPrd(cfg.offTmr * 60000ul);
  if (cfg.autoCh) switchTmr.restart();
  switchEff();
  cfg.turnOff = false;
  strip->setLeds(leds, cfg.ledAm);
  udp.begin(8888);
  schedBegin(WiFi.status() == WL_CONNECTED);   // NTP только при подключении к роутеру (в режиме точки доступа интернета нет)
  webBegin();   // веб-интерфейс и mDNS (gyvertwink.local)
}

// ================== LOOP ==================
void loop() {
  button();   // опрос кнопки

  // менеджер епром
  EEcfg.tick();
  EEeff.tick();
  EEpwr.tick();
  EEfx.tick();
  EEsched.tick();
  EEguard.tick();
  EEfire2.tick();
  EEcolor.tick();
  EEzones.tick();
  EEfx2.tick();
  EEsegs.tick();
  EEmeteor.tick();
  EEmeteorCfg.tick();

  parsing();  // парсим udp
  webTick();  // веб-интерфейс
  vcalibTick();   // калибровка по видео (если запущена)
  schedTick();    // расписание

  // таймер принудительного показа эффектов: после него возвращается текущий эффект,
  // а менять его на следующий можно только при включенной автосмене
  if (forceTmr.ready()) {
    forceTmr.stop();
    if (cfg.autoCh) {
      switchEff();
      switchTmr.restart();
    }
  }

  // форс выключен и настало время менять эффект
  if (!forceTmr.state() && switchTmr.ready()) switchEff();

  // таймер выключения
  if (offTmr.ready()) {
    offTmr.stop();
    cfg.turnOff = false;
    cfg.power = false;
    ledsShow(0);
    EEcfg.update();
    DEBUGLN("Off tmr");
  }

  diagWifiCheck();   // диагностика (diag.ino): вернуть Wi-Fi, если был выключен командой на время теста
  ledTestCheckTimeout();   // тест кольорів ділянок (ledtest.ino): автоматичне відновлення при втраті зв'язку
  wizCheckTimeout();   // майстер калібрування RGB (rgbwizard.ino): тайм-аут кроку каналу й зняття оверрайду
                        // confirm-кроку, коли підлеглий ledtest вже зупинився сам - ПІСЛЯ ledTestCheckTimeout,
                        // щоб побачити вже оновлений ledTestMode цього самого кадру

  // показываем эффект, если включены; активный диагностический шаблон (diag.ino) и тест кольорів ділянок
  // (ledtest.ino) тимчасово його підміняють - взаємовиключно, той самий принцип, що й у diag.ino
  if (!calibF && !otaBusy && cfg.power) {
    if (wiz.step == WIZ_STEP_CHANNEL) wizRenderChannel();
    else if (ledTestMode) ledTestRender();
    else if (diagMode) diagRender();
    else effects();
  }
}
