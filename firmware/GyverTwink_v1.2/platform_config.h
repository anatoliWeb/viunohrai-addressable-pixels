#pragma once

#include <Arduino.h>

#if defined(ESP8266)
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266mDNS.h>

using GTWebServer = ESP8266WebServer;
#define GT_LED_PIN D1
#define GT_BUTTON_PIN D3
#define GT_DEFAULT_LED_AMOUNT 50
#define GT_MDNS_UPDATE() MDNS.update()
#define GT_FS_BEGIN() LittleFS.begin()
#elif defined(ESP32)
// FASTLED_RMT_BUILTIN_DRIVER пробовали как обход мерцания эффектов - на практике дал регресс
// (лента перестаёт загораться вообще после нескольких минут работы/переключения power).
// Оставлен выключенным; см. platform_config.h историю и TASK-DONE.md.
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Adafruit_NeoPixel.h>

using GTWebServer = WebServer;
// На конкретной плате DATA и кнопка подключены наоборот относительно исходного плана (GPIO4/GPIO3):
// перепутаны провода при монтаже, перешивать решили в коде, а не перепаивать.
#define GT_LED_PIN 3
#define GT_BUTTON_PIN 4
#define GT_DEFAULT_LED_AMOUNT 450
#define GT_MDNS_UPDATE() ((void)0)
// ESP32 LittleFS.begin() по умолчанию НЕ форматирует раздел при неудачном монтировании (formatOnFail=false),
// в отличие от ESP8266 (автоформат по умолчанию) - без этого сцены никогда не заработали бы на новой плате.
#define GT_FS_BEGIN() LittleFS.begin(true)
#else
#error "Unsupported board: expected ESP8266 or ESP32"
#endif

#define GT_BUTTON_MODE INPUT_PULLUP
