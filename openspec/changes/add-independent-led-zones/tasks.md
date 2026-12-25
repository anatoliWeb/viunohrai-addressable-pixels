# Tasks

## 1. OpenSpec і підготовка

- [x] 1.1 Прочитати `TASK-DONE.md` Cycle 01, заархівувати `add-esp32-c3-platform-support` (`openspec archive`), очистити `TASK-DONE.md` рівно один раз.
- [x] 1.2 Створити зміну `add-independent-led-zones`: `proposal.md`, `design.md`, `tasks.md`, дельти специфікацій `led-zone-management` (нова) і `pixel-installation-configurations` (модифікована).
- [x] 1.3 `openspec validate add-independent-led-zones --strict` — Valid.

## 2. Модель даних і EEPROM

- [x] 2.1 Додати в `types.h`: `Zone`, `ZonesCfg`, `MAX_ZONES`, `ZONE_NAME_LEN`, константи режимів (`ZONES_MODE_GLOBAL`/`ZONES_MODE_ZONES`), гелпери `zoneEnabled`/`zoneReverse`/`zoneUseColor`.
- [x] 2.2 Додати глобальний об'єкт `zonesCfg` і `EEManager EEzones` в кінці ланцюга EEPROM (`GyverTwink_v1.2.ino`), не зсуваючи наявні блоки; оновити `static_assert` розміру і за потреби `EEPROM_SIZE` (лишаючись ≤ 4096).
- [x] 2.3 Перевірити міграцію: стара EEPROM без блока зон → `mode=Global`, `count=0`, калібрування і інші блоки незмінні (host-тест).

## 3. Рушій ефектів (без дублювання)

- [x] 3.1 Виділити з `effects()` чистий рендерер `renderEffect(a, b, effectN, scale, speed, ZoneRuntime&)`, що пише в `leds[a..b)`.
- [x] 3.2 Додати `fxMirror` (напрямок, віддзеркалення X через `effXAt(i)`) і `fxOverridePal` (колір зони замість палітри) як тонкі перемикачі всередині рендерера; задокументувати, що «Вогонь»/«Вогонь v2» не підтримують `useColor` (рахують колір з температури).
- [x] 3.3 `effectsRenderGlobal` — чинна поведінка Cycle 01 на `[0, cfg.ledAm)`, без регресій (усі наявні host-тести проходять без зміни очікувань).
- [x] 3.4 `effectsRenderZones` — чистить `leds[0..ledAm)` в чорний, по колу рендерить кожну увімкнену зону з локальними межами калібрування (`mm` тимчасово підмінюється), власним `ZoneRuntime`, застосовує яскравість зони.
- [x] 3.5 `effects()` обирає `Global`/`Zones` за `zonesCfg.mode` і робить рівно один виклик виводу на кадр.

## 4. Вихідний шар кольорів (colorder.ino)

- [x] 4.1 `ledsShowZones(bri)`: у `Global` — чинний `ledsShow`; у `Zones` — переставляє байти кожної увімкненої зони власним порядком, один виклик `strip->showLeds`, повертає буфер.
- [x] 4.2 Підтвердити тестом (`make -C tests` перевіряє `strip->showLeds` лише через `colorder.ino`), що пряма зміна рушія ефектів і виклик виводу не обходять цей шар.

## 5. CRUD зон і валідація (zones.ino)

- [x] 5.1 `zoneValidateRange`, `zoneFindOverlap` (виключаючи зону, що редагується), ліміт `MAX_ZONES`.
- [x] 5.2 `zoneCreate`/`zoneUpdate`/`zoneDelete` зі збереженням у EEPROM («все або нічого» при помилці).
- [x] 5.3 `zonesSetMode`, підсвічування меж зони (`zoneHighlight`/`zoneHighlightOff`) за зразком наявного `ledHighlight`.
- [x] 5.4 Пресет «Ялинка 450»: дві зони (0–399, 400–449), порядок кольорів успадкований з `colorOrder.order`; вимагає `cfg.ledAm == 450`.

## 6. API (web.ino)

- [x] 6.1 `GET /api/zones` — режим, ліміт, список зон.
- [x] 6.2 `POST /api/zones` — створення/редагування (параметр `i`), валідація меж і перекриття, «все або нічого».
- [x] 6.3 `POST /api/zones/delete` — видалення за індексом.
- [x] 6.4 `POST /api/zones/mode` — перемикання `Global`/`Zones`.
- [x] 6.5 `POST /api/zones/highlight` — підсвічування/зняття підсвічування меж зони.
- [x] 6.6 `POST /api/zones/preset` — застосування пресету «Ялинка 450».
- [x] 6.7 Підтвердити: `/api/state`, `/api/set`, `/api/effect`, UDP-протокол не змінили поведінку для клієнтів без зон (Android-сумісність).

## 7. Вебінтерфейс

- [x] 7.1 Нова вкладка «Зони» в `web/index.html` (список, форма редагування, перемикач режиму, пресет, підсвічування, візуалізація діапазонів).
- [x] 7.2 `web/app.js`: `initZones`/`renderZones`/API-виклики за стилем наявних вкладок (`initScenes`, `initCoords`).
- [x] 7.3 `web/style.css`: стилі зон без зміни наявних класів.
- [x] 7.4 Перегенерувати `firmware/GyverTwink_v1.2/web_page.h` (`tools/gen_web.py --check` і без `--check`).

## 8. Тести

- [x] 8.1 `tests/host_env.h`: підключити `zones.ino`, додати глобальні об'єкти зон за зразком інших блоків.
- [x] 8.2 `tests/test_zones_cases.h`: валідація меж/перекриття, ліміт зон, CRUD, незалежність рендера (дві зони, різні ефекти/швидкість/яскравість/колір/порядок, не чіпають одна одну), вимкнення зони, межі 400/401, Global⇄Zones без втрати налаштувань, міграція без зон, 450 і 1000 LED, пресет «Ялинка 450».
- [x] 8.3 Запустити `make -C tests` (C++, ASan/UBSan), `make -C tests stand` (протокол), `node --test web/test/*.mjs`, повний e2e (`tests/web/ui_test.mjs`), Android `:core:test`.
- [x] 8.4 `pio run -e esp32_c3_supermini` і `pio run -e d1_mini` — обидві збірки успішні; зафіксувати Flash/RAM до і після.

## 9. Звіт

- [x] 9.1 Оновити `TASK-DONE.md`: виконані завдання, архітектура зон, результати тестів, розміри прошивок, обмеження, шлях до `firmware.bin`, інструкція «Ялинка 450», готовність до фізичного прошивання (яке в цьому циклі не виконується).
