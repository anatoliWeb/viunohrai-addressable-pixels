# Правила роботи над проєктом

- Спільна прошивка: `firmware/GyverTwink_v1.2/`; не дублювати скетчі платформ.
- PlatformIO конфігурація: `platformio.ini`; зберігати ESP8266 D1/D3 і ліміт `LED_MAX=1000`.
- ESP32-C3: DATA GPIO3, кнопка GPIO4, `INPUT_PULLUP`, активний LOW (змінено з початкового плану GPIO4/GPIO3 після фізичного приймання — на платі дроти підключені саме так, перешивати рішили в коді). BLE поза Cycle 01; фізичне прошивання виконано й підтверджено під час бринг-апу.
- OpenSpec вимоги Cycle 01 — `openspec/changes/add-esp32-c3-platform-support/`; документація українською.
- Перевіряти обидва PlatformIO environment і доступні тести. Фіксувати фактичні результати у `TASK-DONE.md`.
- Не робити commit, push, merge, release, tag чи зміни `main` без окремого дозволу.
