# Tasks

## 1. P0 — Межі циклу та аудит

- [x] 1.1 SHA `aedeeaf8b4f3c310d0dd257d62ed63feb6bd6767` ідентичний у `esp32-port`, `main`, `master`; локальних комітів немає, лише незакомічені зміни робочого дерева. Робота виконується тільки в `esp32-port`.
- [x] 1.2 Таблицю сумісності (GPIO, Wi-Fi, HTTP, UDP, mDNS, LittleFS, EEPROM, OTA, час, таймери, watchdog, FastLED, кнопка, Android-протокол) доповнено в `docs/ESP32_C3.md`; кожен рядок підтверджено кодом фреймворку або успішною збіркою.
- [x] 1.3 Перевірити board definition `esp32-c3-devkitm-1`, розміри Flash, partition table, CDC/Serial, upload і RISC-V toolchain через `pio boards`, метадані платформи та збірку; зафіксувати, що окремого SuperMini ID немає. Фізичний USB/upload лишається неперевіреним.
- [x] 1.4 Усі вендорні залежності (`EEManager`, `SimplePortal`, `EncButton` — GyverLibs/AlexGyver; `FastLED`) та проєкт — MIT; Arduino-ESP32 core — LGPL-2.1-or-later, та сама модель ліцензування, що й у наявного ESP8266 core. Конфліктів не виявлено.

## 2. P0 — Платформна конфігурація та збірка

- [x] 2.1 Додати `esp32_c3_supermini` на підтвердженому доступному board ID, не змінюючи `d1_mini`; перевірити обидва target через `pio project config` і збірку.
- [x] 2.2 Винести апаратні піни/режим кнопки в одну платформну конфігурацію: ESP8266 лишається D1/D3, ESP32-C3 отримує DATA GPIO3 / кнопку GPIO4 (уточнено під фактичне підключення плати під час бринг-апу, було GPIO4/GPIO3), `INPUT_PULLUP`, активний LOW; перевірено компіляцією обох target і фізично на платі.
- [x] 2.3 Адаптувати спільні include та API для Wi-Fi, WebServer, mDNS, файлової системи, часу й OTA, не видаляючи чинні функції; підтвердити `pio run -e d1_mini` і `pio run -e esp32_c3_supermini`.
- [x] 2.4 Перевірити FastLED 3.5.0 і вивід через `ledsShow()` на C3; за потреби закріпити сумісну ESP32-залежність без регресії ESP8266.
- [x] 2.5 Перевірити EEPROM-емуляцію, commit, `EEManager` та всі блоки/ключі; зберегти формат і ліміт 1000. Підтверджено: `updateNow()`/`reset()` коректно викликають `EEPROM.commit()` на обох платформах (ESP32 EEPROM-клас — блоб у NVS без власного `update()`, тому попередня гілка `#ifdef ESP8266`/`EEPROM.update()` для ESP32 взагалі не скомпілювалась би — прибрана правильно). `make -C tests` (139 тестів, ASan/UBSan) підтверджує поведінку.
- [x] 2.6 Зібрати обидва середовища, записати версії toolchain/Core/бібліотек, попередження, розміри firmware.bin, Flash і статичну RAM; отримати значення з фактичного PlatformIO build output.

## 3. P1 — Тести та інтеграція

- [x] 3.1 `make -C tests` виконано через WSL (Ubuntu, g++ 13.3.0) — попередній звіт помилково стверджував недоступність `make` на Windows, не перевіривши WSL. Під час першого запуску тест не компілювався (`GT_MDNS_UPDATE` не оголошено в `tests/host_env.h`) — дефект виправлено, після цього всі 139 тестів пройшли (ASan/UBSan).
- [x] 3.2 Протокольний стенд (`make -C tests stand`) — усі перевірки пройшли. Чисті Node-тести сторінки — 51 тест пройшов. `tools/gen_web.py --check` — OK. `tools/make_android_sketch.py --check` падає через CRLF в робочій копії Windows (`core.autocrlf`); перевірено на git-блобі HEAD — SHA256 збігається з очікуваним, вихідний вміст коректний, це не дефект прошивки і поза межами Cycle 01.
- [x] 3.3 Android `:core:test` (Gradle 8.14.3 + Temurin JDK 17 через WSL) — BUILD SUCCESSFUL, логіка оболонки не зачіпалась і не регресувала. Модуль `app` вимагає Android SDK, якого немає в середовищі; не встановлювався, оскільки `android/` не змінювався в Cycle 01.
- [x] 3.4 Додати обидва обов’язкові environments у CI matrix і перевірку build exit code та звіт про Flash/RAM; GitHub CI локально не запускався.

## 4. P1 — Документація Cycle 01

- [x] 4.1 `AGENTS.md` існує, українською, описує спільну прошивку, межі ESP8266/ESP32-C3 (GPIO4/GPIO3), посилання на OpenSpec, вимогу тестів і заборону commit/push/merge/release/tag без дозволу; узгоджено з кореневими інструкціями користувача.
- [x] 4.2 `TASK.md` містить межі Cycle 01 і посилання на OpenSpec change, без дублювання `AGENTS.md`/`ROADMAP.md`.
- [x] 4.3 Створити/доповнити README та `docs/ESP32_C3.md`: таблиця сумісності, збірка, апаратні конфігурації й обмеження; фізичний upload явно позначено неперевіреним.
- [x] 4.4 Описати «Ялинка 450»: один DATA, нумерація/індекси, 5 V, 74AHCT125, 330 Ω, невідомі чипи/порядки кольору; `LED_MAX=1000` не змінювався.
- [x] 4.5 Чек-лист апаратного приймання в `docs/ESP32_C3.md` (COM-порт/boot mode, перший upload, Serial Monitor, DATA на малій ділянці, кнопка, Wi-Fi, веб, LittleFS, OTA, повна стрічка лише в кінці); фізичний upload виконано, DATA/кнопка на платі виявились переплутані відносно плану — виправлено в `platform_config.h` (GPIO3 DATA / GPIO4 кнопка), стрічка працює.
- [x] 4.6 Додати Roadmap із Cycle 01–06 та позначити Cycle 02–06 як майбутні, не реалізовані в цьому циклі.
- [x] 4.7 Доповнити `TASK-DONE.md` початковим SHA, результатами збірок/тестів, артефактами, blockers і hardware status; попередній запис збережено.

## 5. P0 — Критерії завершення циклу

- [x] 5.1 Виконати `openspec validate add-esp32-c3-platform-support --strict`; зміна валідна, невиконані вимоги лишилися відкритими.
- [x] 5.2 Перевірити фінальний `git status`, diff і гілку `esp32-port`; commit, push, merge, release та фізичний flash не виконувалися.
- [x] 5.3 У `TASK-DONE.md` окремо вказати BUILD VERIFIED, HOST TESTED, HARDWARE VERIFIED і NOT VERIFIED.

## Workflow follow-up

- Архівувати OpenSpec-зміну лише після виконання її обов’язкових критеріїв і окремої перевірки звіту.
- Cycle 02–06 залишити roadmap-only; починати їх лише за окремим запитом.
