// e2e-тест каталога эффектов, плейлистов зон и вкладки «Участки»: настоящий код прошивки (gt_host) + страница из web_page.h.
// Запуск: node tests/web/ui_cycle03_test.mjs ./tests/gt_host   (из корня репозитория)
// gt_host не выполняет loop(): тестовые кадры, смену цветов по таймеру и тайм-ауты он не считает,
// такие состояния подставляются перехватом ответов (page.route).
import { spawn } from 'node:child_process';
import dgram from 'node:dgram';
import net from 'node:net';
import { createRequire } from 'node:module';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';

// вкладки из меню «Ещё» скрыты, пока меню закрыто
async function openTab(page, name) {
  const button = '#tabs [data-tab=' + name + ']';
  if (!(await page.isVisible(button))) await page.click('#moreBtn');
  await page.click(button);
}

const require = createRequire(import.meta.url);
const { chromium } = require('playwright');

let failed = 0;
let passed = 0;
function check(cond, msg) {
  console.log((cond ? '  ok:   ' : '  FAIL: ') + msg);
  if (cond) passed++; else failed++;
}
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
async function until(fn, ms = 4000) {
  const end = Date.now() + ms;
  while (Date.now() < end) {
    try { if (await fn()) return true; } catch (e) { /* ещё нет */ }
    await sleep(40);
  }
  return false;
}
const freeTcp = () => new Promise((resolve) => { const s = net.createServer(); s.listen(0, '127.0.0.1', () => { const p = s.address().port; s.close(() => resolve(p)); }); });
const freeUdp = () => new Promise((resolve) => { const s = dgram.createSocket('udp4'); s.bind(0, '127.0.0.1', () => { const p = s.address().port; s.close(() => resolve(p)); }); });

const exe = process.argv[2] || './tests/gt_host';
const shots = process.env.GT_SHOTS || path.join(os.tmpdir(), 'gt-shots');
fs.mkdirSync(shots, { recursive: true });
const fsDir = fs.mkdtempSync(path.join(os.tmpdir(), 'gt-fs-'));
const webPort = await freeTcp();
const server = spawn(exe, [String(await freeUdp())], { env: { ...process.env, GT_WEB_PORT: String(webPort), GT_FS_DIR: fsDir } });
await new Promise((resolve) => server.stdout.on('data', (d) => { if (String(d).includes('READY')) resolve(); }));
server.stderr.on('data', (d) => process.stderr.write(d));
const base = `http://127.0.0.1:${webPort}`;

const get = async (p) => (await fetch(base + p)).json();
const post = async (p, params) => (await fetch(base + p, { method: 'POST', headers: { 'X-Requested-With': 'GyverTwink', 'Content-Type': 'application/x-www-form-urlencoded' }, body: new URLSearchParams(params) })).json();

const browser = await chromium.launch();
const ctx = await browser.newContext({ viewport: { width: 375, height: 740 }, deviceScaleFactor: 2 });
const page = await ctx.newPage();
const jsErrors = [];
page.on('pageerror', (e) => jsErrors.push(String(e)));
page.on('console', (m) => { if (m.type() === 'error' && !m.text().includes('Failed to load resource')) jsErrors.push(m.text()); });
let requests = [];
let active = 0;
let maxActive = 0;
page.on('request', (r) => {
  if (!r.url().includes('/api/')) return;
  requests.push({ method: r.method(), url: r.url().replace(base, ''), body: r.postData() || '' });
  if (r.url().includes('/api/effect?')) maxActive = Math.max(maxActive, ++active);
});
page.on('requestfinished', (r) => { if (r.url().includes('/api/effect?')) active--; });
const posts = (p) => requests.filter((r) => r.method === 'POST' && r.url === p);

const tab = (name) => openTab(page, name);
const text = (sel) => page.textContent(sel);
const value = (sel) => page.$eval(sel, (e) => e.value);
const listNumbers = () => page.$$eval('#effList button', (all) => all.map((b) => Number(b.dataset.n)));
// 30 событий input подряд, как при движении пальца по ползунку
const drag = (sel, to) => page.$eval(sel, (el, to) => { for (let i = 29; i >= 0; i--) { el.value = to - i; el.dispatchEvent(new Event('input', { bubbles: true })); } }, to);
const answer = (accept) => page.once('dialog', (d) => (accept ? d.accept() : d.dismiss()));

// страница не шире экрана, ни один видимый элемент не выходит за край и не обрезает свой текст
const layoutProblems = () => page.evaluate(() => {
  const out = [];
  if (document.documentElement.scrollWidth > window.innerWidth) out.push('горизонтальная прокрутка ' + document.documentElement.scrollWidth);
  for (const el of document.querySelectorAll('body *')) {
    const r = el.getBoundingClientRect();
    if (!r.width || !r.height || el.closest('#toast')) continue;
    const id = el.tagName.toLowerCase() + (el.id ? '#' + el.id : '') + ' «' + (el.textContent || '').trim().slice(0, 30) + '»';
    if (r.left < -0.5 || r.right > window.innerWidth + 0.5) out.push('за краем: ' + id);
    else if (el.tagName === 'BUTTON' && el.scrollWidth > el.clientWidth + 1) out.push('обрезан: ' + id);
    else if (el.tagName === 'SELECT') {
      const g = document.createElement('canvas').getContext('2d');
      g.font = getComputedStyle(el).font;
      const shown = el.selectedOptions[0] ? el.selectedOptions[0].textContent : '';
      if (g.measureText(shown).width + 36 > r.width) out.push('не помещается выбранный пункт: ' + id + ' → ' + shown);
    }
  }
  return out;
});
async function layout(name) {
  const bad = await layoutProblems();
  const width = page.viewportSize().width;
  check(bad.length === 0, `${name}, ${width}px: без прокрутки и обрезанных элементов` + (bad.length ? ' — ' + bad.slice(0, 6).join('; ') : ''));
  await page.screenshot({ path: path.join(shots, `${name}_${width}.png`), fullPage: true });
}

try {
  await page.goto(base + '/');
  check(await until(async () => (await text('#conn')) === 'на зв’язку'), 'страница на связи');

  console.log('каталог эффектов');
  await tab('effects');
  check((await listNumbers()).length === 33, '33 эффекта');
  await page.fill('#effSearch', 'комет');
  check((await listNumbers()).join() === '30,31', 'поиск по названию');
  await page.fill('#effSearch', '28');
  check((await listNumbers()).join() === '28', 'поиск по номеру');
  await page.fill('#effSearch', 'нет такого');
  check((await listNumbers()).length === 0 && await page.isVisible('#effListEmpty'), 'пустой результат с подсказкой');
  await page.fill('#effSearch', '');
  await page.selectOption('#effCat', '4');
  check((await listNumbers()).join() === '24,28', 'категория «Огонь»');
  await page.selectOption('#effCat', '7');
  check((await listNumbers()).join() === '30,31,32', 'категория «Комета»');
  await page.selectOption('#effCat', '');
  await page.click('#effFilters [data-filter=fav]');
  check(await until(async () => (await text('#effListInfo')).startsWith('Показано'), 10000), 'избранное загружено');
  check(maxActive === 1, 'избранное запрашивается по одному эффекту (одновременно: ' + maxActive + ')');
  const favs = await listNumbers();
  await page.click('#eff-' + favs[1]);
  check(await until(() => page.isVisible('#effEditor')), 'редактор эффекта открыт');
  await page.uncheck('#effFav');
  check(await until(async () => !(await listNumbers()).includes(favs[1])), 'снятый с избранного эффект исчезает из фильтра');
  await page.click('#effFilters [data-filter=recent]');
  check((await listNumbers()).includes(favs[1]), 'он же есть в «Недавних»');
  await page.click('#effFilters [data-filter=all]');

  console.log('параметры по маске');
  const scaleAt = async (n) => {
    await page.click('#eff-' + n);
    await until(async () => (await text('#effName')).startsWith(n + '.'));
    return (await page.isVisible('#effScaleRow')) ? text('#effScale-label') : null;
  };
  check((await scaleAt(0)) === 'Масштаб', 'градиент: «Масштаб»');
  check((await scaleAt(22)) === 'Щільність', 'звёзды: «Плотность»');
  check((await scaleAt(29)) === null, 'дыхание Pixel Lab: регулятора масштаба нет');
  check((await scaleAt(30)) === 'Хвіст', 'комета: «Хвост»');
  check(await page.isHidden('#fire2Box'), 'настройки формы огня скрыты');
  await scaleAt(28);
  check(await page.isVisible('#fire2Box'), 'у «Огня v2» они видны');

  console.log('частота запросов от ползунков');
  await scaleAt(0);
  await sleep(300);
  requests = [];
  await drag('#effScale', 120);
  await sleep(500);
  check(posts('/api/effect').length === 1 && posts('/api/effect')[0].body.includes('scale=120'), 'масштаб: 30 событий → один запрос с последним значением');
  await tab('control');
  requests = [];
  await drag('#bright', 90);
  await sleep(500);
  check(posts('/api/set').length === 1 && posts('/api/set')[0].body === 'bright=90', 'яркость: 30 событий → один запрос');

  console.log('диагностика');
  await tab('device');
  await page.uncheck('#diagAuto');
  const frozen = await text('#diagLed');
  await post('/api/set', { ledAm: 77 });
  await until(async () => (await value('#ledAm')) === '77', 5000);
  check((await text('#diagLed')) === frozen, 'при выключенном автообновлении значения не меняются');
  await page.check('#diagAuto');
  check(await until(async () => (await text('#diagLed')) === '77'), 'после включения обновляются');
  await post('/api/set', { ledAm: 450 });
  await until(async () => (await value('#ledAm')) === '450', 5000);

  console.log('редактор плейлиста');
  await post('/api/zones', { name: 'Ёлка нижняя', start: 0, end: 399 });
  await post('/api/zones', { name: 'Звезда', start: 400, end: 449 });
  await post('/api/zones/mode', { mode: 1 });
  await tab('zones');
  check(await until(async () => (await page.$$('#zoneList li')).length === 2), 'две зоны');
  const playlist = () => get('/api/zones/playlist?i=0');
  const openZone = async (i) => {
    await page.click(`#zoneList li:nth-child(${i + 1}) .edit`);
    await until(async () => (await page.isVisible('#plCard')) && (await text('#plActive')) !== '');
  };
  await openZone(0);
  check(!(await page.$('#zOrder')), 'порядка цветов в редакторе зоны нет');
  await page.selectOption('#zEff', '29');
  check(await page.isHidden('#zScaleRow'), 'зона: у эффекта 29 нет масштаба');
  await page.selectOption('#zEff', '24');
  check(await page.isHidden('#zUseColorRow'), 'зона: у огня нет «своего цвета»');
  await page.selectOption('#zEff', '0');
  check(await page.isVisible('#zUseColorRow'), 'зона: у градиента есть «свой цвет»');
  check((await value('#plMode')) === '0' && await page.isDisabled('#plNext'), 'режим «Один эффект», «Следующий» выключен');

  const addSlot = async (eff, dur) => {
    const n = (await playlist()).count;
    await page.selectOption('#plAddEff', String(eff));
    await page.fill('#plAddDur', String(dur));
    await page.click('#plAddBtn');
    await until(async () => (await page.$$('#plSlotList > li')).length === n + 1);
  };
  await addSlot(5, 7);
  check((await value('#zEff')) === '5', 'в режиме «Один эффект» поле эффекта зоны следует за слотом');
  await page.click('#zSave');
  check(await until(async () => (await get('/api/zones')).zones[0].eff === 5) && (await playlist()).slots[0].eff === 5, 'сохранение зоны не затирает слот старым эффектом');
  await until(() => page.isHidden('#zoneEditor'));
  await openZone(0);
  await addSlot(29, 9);
  await addSlot(24, 11);
  await addSlot(30, 13);
  check(await page.isHidden('#plAddRow'), 'после четырёх слотов добавить нельзя');
  let pl = await playlist();
  check(pl.slots.map((s) => s.eff + ':' + s.dur).join() === '5:7,29:9,24:11,30:13', 'слоты дошли до прошивки');

  await page.selectOption('#plMode', '2');
  check(await until(async () => (await playlist()).mode === 2) && await until(async () => !(await page.isDisabled('#plNext'))), 'режим «По порядку», «Следующий» доступен');
  await page.click('#plNext');
  check(await until(async () => (await text('#plActive')).startsWith('29.')), '«Следующий эффект» переключает активный');
  await post('/api/zones/playlist/next', { i: 0 });
  check(await until(async () => (await text('#plActive')).startsWith('24.'), 5000), 'смена на гирлянде видна без действий на странице');

  const slot = (k) => `#plSlotList > li:nth-child(${k + 1})`;
  const openOv = (k) => page.click(`${slot(k)} .pl-slot-head button:has-text("Параметри")`);
  const ovLabels = (k) => page.$$eval(`${slot(k)} .pl-slot-ov label`, (all) => all.map((l) => l.textContent).join('|'));
  check((await ovLabels(1)).includes('швидкість') && !/масштаб|напрямок/.test(await ovLabels(1)), 'слот с эффектом 29: без масштаба и направления');
  check(!(await ovLabels(2)).includes('колір') && (await ovLabels(2)).includes('напрямок'), 'слот с огнём: без цвета, с направлением');
  check((await ovLabels(3)).includes('хвіст'), 'слот с кометой: «хвост»');
  await openOv(0);
  const colorSlider = `${slot(0)} input[aria-label="Червоний"]`;
  check(await page.isDisabled(colorSlider), 'ползунки цвета неактивны без переопределения');
  await page.check('#plOvColor0');
  check(await until(async () => (await playlist()).slots[0].ovF === 8) && await until(async () => !(await page.isDisabled(colorSlider))), 'переопределение цвета включено');
  await page.check('#plOv0_2');
  check(await until(async () => (await playlist()).slots[0].ovF === 10), 'переопределение скорости добавлено к цвету');
  await sleep(300);
  const speed = `${slot(0)} .pl-slot-ov .row:nth-child(2) input[type=range]`;
  await page.$eval(speed, (e) => { e.dataset.mark = '1'; });
  requests = [];
  await drag(speed, 200);
  await sleep(600);
  check(posts('/api/zones/playlist/slot').length === 1 && (await playlist()).slots[0].ovSpeed === 200, 'перевизначение: 30 событий → один запрос');
  check((await page.$eval(speed, (e) => e.dataset.mark)) === '1', 'ползунок не пересоздаётся во время движения');
  await layout('zones_playlist');

  await page.fill(`${slot(1)} input[type=number]`, '999');
  await page.dispatchEvent(`${slot(1)} input[type=number]`, 'change');
  check(await until(async () => (await value(`${slot(1)} input[type=number]`)) === '9'), 'неверная длительность: поле возвращается к значению гирлянды');

  answer(true);
  await page.click(`${slot(0)} button:has-text("Видалити")`);
  check(await until(async () => (await playlist()).count === 3), 'слот удалён');
  check(await until(async () => (await page.$$('#plSlotList > li')).length === 3 && (await page.isHidden(`${slot(0)} .pl-slot-ov`))), 'раскрытая панель не переехала на соседний слот');

  const raw = await (await fetch(base + '/api/zones/playlist/presets')).text();
  let presets = null;
  try { presets = JSON.parse(raw).presets; } catch (e) { /* проверка ниже */ }
  check(presets !== null, 'прошивка отдаёт список пресетов корректным JSON' + (presets ? '' : ': ' + raw.slice(-90)));
  if (!presets) {
    check(await until(async () => (await text('#plPresetError')).includes('не отримано')) && await page.isDisabled('#plPresetBtn'), 'страница сообщает о повреждённом списке пресетов');
    // дальше проверяется страница с исправным списком: применяет пресет настоящая прошивка
    presets = [{ i: 0, name: 'Універсальний', mode: 2, count: 4 }, { i: 1, name: 'Спокійний', mode: 2, count: 3 }];
    await page.route('**/api/zones/playlist/presets', (route) => route.fulfill({ json: { presets } }));
    await page.reload();
    await tab('zones');
    await until(async () => (await page.$$('#zoneList li')).length === 2);
    await openZone(0);
  }
  check(await until(async () => (await page.$$('#plPreset option')).length === presets.length), presets.length + ' пресетов');
  await page.selectOption('#plPreset', '1');
  answer(true);
  await page.click('#plPresetBtn');
  check(await until(async () => (await playlist()).count === presets[1].count && (await playlist()).mode === presets[1].mode), 'пресет применён');
  await page.selectOption('#plCopyTo', '1');
  answer(true);
  await page.click('#plCopyBtn');
  check(await until(async () => JSON.stringify((await get('/api/zones/playlist?i=1')).slots) === JSON.stringify((await playlist()).slots)), 'плейлист скопирован во вторую зону');
  await page.selectOption('#plMode', '1');
  check(await until(async () => { const p = await playlist(); return p.mode === 1 && p.ref === 1; }) && (await value('#plRef')) === '1', 'первая зона повторяет вторую, а не себя');
  await page.selectOption('#plMode', '4');
  check(await until(async () => (await playlist()).mode === 4), 'режим «Синхронно»');
  await page.click('#zCancel');

  console.log('участки');
  await tab('strip');
  check(await until(async () => (await text('#segWarn')).startsWith('Ділянок немає')), 'без участков: общий порядок');
  check((await page.$$eval('#segOrder option', (o) => o.map((x) => x.textContent))).join() === 'RGB,RBG,GRB,GBR,BRG,BGR', 'все 6 порядков');
  const segments = async () => (await get('/api/segments')).segments;
  const addSegment = async (name, start, end, order) => {
    await page.click('#segAdd');
    await page.fill('#segName', name);
    await page.fill('#segStart', String(start));
    await page.fill('#segEnd', String(end));
    await page.selectOption('#segOrder', String(order));
    await page.click('#segSave');
  };
  await addSegment('Низ', 1, 100, 0);
  check(await until(async () => (await segments()).length === 1), 'участок создан');
  check((await segments())[0].start === 0 && (await segments())[0].end === 99, 'на странице с 1, в прошивке с 0');
  await addSegment('Пересекает', 100, 150, 1);
  check(await until(async () => (await text('#segHint')).includes('Перетинається з ділянкою «Низ» (1–100)')), 'пересечение: понятное сообщение');
  check((await segments()).length === 1, 'участок не создан');
  await page.fill('#segStart', '200');
  await page.fill('#segEnd', '101');
  await page.click('#segSave');
  check((await text('#segHint')).includes('не більшим за останній'), 'начало больше конца');
  await page.click('#segCancel');
  await page.click('#segAdd');
  await page.fill('#segName', 'Середина');
  check((await value('#segName')) === 'Середин', 'название участка обрезается до 15 байт уже в поле');
  await page.click('#segCancel');
  await addSegment('Центр', 101, 200, 3);
  await until(async () => (await segments()).length === 2);
  await addSegment('Верх', 401, 450, 5);
  check(await until(async () => (await segments()).length === 3), 'три участка');
  check(await until(async () => (await text('#segWarn')).includes('201–400')), 'предупреждение о непокрытых светодиодах');
  await page.click('#segList li:nth-child(3) .edit');
  await page.selectOption('#segOrder', '4');
  await page.click('#segSave');
  check(await until(async () => (await segments())[2].order === 4), 'порядок участка изменён');

  console.log('уменьшение числа светодиодов');
  answer(false);
  await page.fill('#cfgLedAm', '300');
  await page.dispatchEvent('#cfgLedAm', 'change');
  check(await until(async () => (await value('#cfgLedAm')) === '450') && (await get('/api/state')).ledAm === 450, 'отказ: число не изменено');
  await tab('control');
  let asked = '';
  page.once('dialog', (d) => { asked = d.message(); d.accept(); });
  await tab('device');
  await page.fill('#ledAm', '300');
  await page.dispatchEvent('#ledAm', 'change');
  check(await until(async () => (await get('/api/state')).ledAm === 300) && asked.includes('ділянки: 1'), 'согласие: изменено после предупреждения');
  check((await segments()).length === 3, 'участки не удалены');
  await tab('strip');
  check(await until(async () => (await text('#segWarn')).includes('«Верх» (401–450) виходить за межу 300')), 'предупреждение об участке за пределом');
  await post('/api/set', { ledAm: 450 });
  await until(async () => (await value('#cfgLedAm')) === '450', 5000);

  console.log('проверка цветов');
  const test = () => get('/api/ledtest');
  check((await text('#ltColorName')) === 'ТЕСТ НЕ ЙДЕ' && (await value('#ltBright')) === '10', 'до запуска: тест не идёт, яркость 10%');
  await page.selectOption('#ltTarget', 'seg1');
  await page.click('#ltColor2');
  check(await until(async () => (await text('#ltColorName')) === 'СИНІЙ'), 'крупное название ожидаемого цвета');
  let info = await text('#ltInfo');
  check(info.includes('має світитися СИНІЙ') && info.includes('101–200') && info.includes('GBR') && info.includes('Колір 3 з 5'), 'диапазон, порядок и шаг: ' + info);
  check((await page.$eval('#ltSwatch', (e) => e.style.background)).includes('0, 0, 255'), 'образец цвета');
  check((await text('#ltStatus')) === 'Контролер прийняв команду.', 'статус команды');
  check((await test()).targetType === 1 && (await test()).a === 1, 'прошивка: выбран участок');
  check(await page.isVisible('#testBanner'), 'плашка о проверке');
  await page.click('#ltNext');
  check(await until(async () => (await text('#ltColorName')) === 'БІЛИЙ'), 'следующий цвет');
  await page.click('#ltPrev');
  check(await until(async () => (await text('#ltColorName')) === 'СИНІЙ'), 'предыдущий цвет');
  requests = [];
  await drag('#ltBright', 40);
  await sleep(600);
  check(posts('/api/ledtest/bright').length === 1 && (await test()).brightPct === 40, 'яркость: один запрос, 40%');
  await page.fill('#ltStep', '2.5');
  await page.click('#ltAuto');
  check(await until(async () => { const t = await test(); return t.mode === 2 && t.stepMs === 2500; }), 'автотест с шагом 2,5 с');
  await page.click('#ltPause');
  check(await until(async () => (await test()).paused === 1) && await until(async () => (await text('#ltInfo')).includes('пауза')), 'пауза');
  await page.click('#ltResume');
  check(await until(async () => (await test()).paused === 0), 'продолжение');
  await layout('strip_test');

  await tab('control');
  check(await page.isVisible('#testBanner'), 'плашка видна на других вкладках');
  await page.reload();
  check(await until(() => page.isVisible('#testBanner'), 6000), 'после перезагрузки страницы состояние теста получено с гирлянды');
  await tab('strip');
  await until(async () => (await page.$$('#segList li')).length === 3);
  await page.route('**/api/ledtest', (route) => route.fulfill({ json: { mode: 2, targetType: 1, a: 1, b: 0, color: 1, brightPct: 40, stepMs: 2500, paused: 0 } }));
  check(await until(async () => (await text('#ltColorName')) === 'ЗЕЛЕНИЙ'), 'смена цвета на гирлянде отражается на странице');
  await page.route('**/api/ledtest', (route) => route.abort());
  check(await until(async () => (await text('#ltStatus')).startsWith('Контролер не відповідає')), 'нет связи: статус сообщает об этом');
  await page.unroute('**/api/ledtest');
  await page.route('**/api/ledtest/stop', (route) => route.fulfill({ status: 500, json: {} }));
  await page.click('#ltStop');
  check(await until(async () => (await text('#ltStatus')).startsWith('Команду не виконано')), 'ошибка команды показана');
  await page.unroute('**/api/ledtest/stop');
  await page.click('#testBannerStop');
  check(await until(async () => (await test()).mode === 0 && (await page.isHidden('#testBanner'))), 'остановка из плашки');
  await post('/api/set', { power: 0 });
  check(await until(() => page.isVisible('#ltPower'), 5000), 'выключенная гирлянда: предупреждение');
  await post('/api/set', { power: 1 });

  console.log('границы участков');
  await page.selectOption('#bndSeg', '1');
  await page.click('#bndFirst');
  check(await until(async () => (await text('#bndLedNow')).includes('світлодіод 101')), 'первый LED участка');
  await page.click('#bndLast');
  check(await until(async () => (await text('#bndLedNow')).includes('світлодіод 200')), 'последний LED');
  await page.click('#bndNext');
  check(await until(async () => (await text('#bndLedNow')).includes('світлодіод 201')) && (await test()).a === 200, 'шаг вперёд');
  await page.click('#bndPrev');
  check(await until(async () => (await test()).a === 199), 'шаг назад');
  await page.fill('#bndLed', '401');
  await page.dispatchEvent('#bndLed', 'change');
  check(await until(async () => (await test()).a === 400 && (await text('#bndLedNow')).includes('401')), 'номер вручную');
  await page.click('#bndWhole');
  check(await until(async () => (await text('#ltInfo')).includes('101–200') && (await test()).targetType === 1), 'весь участок');
  await page.selectOption('#bndSegB', '2');
  await page.click('#bndAlt');
  check(await until(async () => (await test()).mode === 3) && await until(async () => (await text('#ltInfo')).includes('«Центр» (101–200) і «Верх» (401–450)')), 'чередование соседних участков');
  await page.click('#ltStop');
  await until(async () => (await test()).mode === 0);

  console.log('порядок RGB');
  const wiz = () => get('/api/wizard');
  const reply = async (ans) => {
    const step = await wiz();
    await page.click(`#wizAnswers [data-ans="${ans}"]`);
    await until(async () => { const w = await wiz(); return w.channel !== step.channel || w.step !== step.step; });
  };
  const start = async () => {
    await page.click('#wizStart');
    await until(() => page.isVisible('#wizChannel'));
  };
  await page.selectOption('#wizSeg', '1');
  await start();
  check((await text('#wizQuestion')).includes('Канал 1 з 3') && (await text('#wizQuestion')).includes('101–200'), 'первый канал');
  check(await page.isDisabled('#ltColor0') && await page.isDisabled('#bndFirst'), 'во время определения ручная проверка выключена');
  await reply(2);
  await until(async () => (await text('#wizQuestion')).includes('Канал 2'));
  await layout('strip_wizard');
  await reply(0);
  await until(async () => (await text('#wizQuestion')).includes('Канал 3'));
  await reply(1);
  check(await until(() => page.isVisible('#wizConfirm')) && (await text('#wizCheck')).includes('BRG'), 'найден порядок, просит подтвердить красный');
  check((await segments())[1].order === 3, 'до подтверждения ничего не сохранено');
  requests = [];
  await page.click('#wizYes');
  check(await until(async () => (await segments())[1].order === 4), 'после подтверждения порядок участка сохранён');
  check((await segments()).length === 3 && (await wiz()).step === 0, 'участок тот же, мастер завершён');
  check(await until(async () => (await text('#wizResult')).includes('Збережено порядок BRG')), 'сообщение о сохранении');

  await start();
  await reply(1);
  await reply(0);
  await reply(2);
  await until(() => page.isVisible('#wizConfirm'));
  await page.click('#wizNo');
  check(await until(async () => (await wiz()).step === 0) && (await segments())[1].order === 4, '«Нет»: ничего не сохранено');
  await start();
  await reply(0);
  await reply(0);
  check(await until(async () => (await text('#wizResult')).includes('двічі')), 'повтор цвета: сообщение');
  await start();
  await reply(3);
  check(await until(async () => (await text('#wizResult')).includes('не світиться')), '«Не светится»: сообщение');
  await start();
  await page.click('#wizCancel');
  check(await until(async () => (await wiz()).step === 0 && (await page.isVisible('#wizIdle'))), 'отмена');
  await page.route('**/api/wizard', (route) => route.fulfill({ json: { step: 2, channel: 3, start: 100, end: 199, proposedOrder: 1 } }));
  await tab('control');
  await tab('strip');
  check(await until(() => page.isVisible('#wizConfirm')) && await page.isDisabled('#wizYes') && (await text('#wizCheck')).includes('тайм-аутом'), 'контрольный тест погас: сохранить нельзя');
  await page.unroute('**/api/wizard');
  await tab('control');
  await tab('strip');
  await until(() => page.isVisible('#wizIdle'));

  console.log('удаление участка');
  answer(true);
  await page.click('#segList li:nth-child(3) .del');
  check(await until(async () => (await segments()).length === 2), 'участок удалён');

  console.log('раскладка');
  for (const width of [375, 1280]) {
    await page.setViewportSize({ width, height: width > 500 ? 900 : 740 });
    for (const name of ['control', 'effects', 'scenes', 'sched', 'vcalib', 'coords', 'zones', 'strip', 'ota']) {
      await tab(name);
      if (name === 'effects') { await page.click('#eff-28'); await until(() => page.isVisible('#fire2Box')); }
      if (name === 'zones') {
        await openZone(0);
        await page.selectOption('#plMode', '2');
        await until(async () => (await page.$$('#plSlotList > li')).length > 0);
        await page.click('#plSlotList > li:first-child .pl-slot-head button:has-text("Параметри")');
      }
      if (name === 'strip') { await page.click('#segList li:first-child .edit'); await page.click('#ltColor0'); }
      await sleep(400);
      await layout(name);
      if (name === 'zones') await page.click('#zCancel');
      if (name === 'strip') { await page.click('#ltStop'); await page.click('#segCancel'); }
    }
  }

  check(jsErrors.length === 0, 'в консоли браузера нет ошибок' + (jsErrors.length ? ': ' + jsErrors.join(' | ') : ''));
} finally {
  await browser.close();
  server.kill();
  fs.rmSync(fsDir, { recursive: true, force: true });
}
console.log(`\npassed ${passed}, failed ${failed}; screenshots: ${shots}`);
process.exit(failed ? 1 : 0);
