'use strict';
// Веб-интерфейс GyverTwink. Один файл без зависимостей: страница вшита в прошивку (gzip),
// интернет не нужен. API описан в docs/WEB_API.md. Исходники: web/, сборка: tools/gen_web.py.

const EFFECT_NAMES = [
  'Вечірка, градієнт', 'Веселка, градієнт', 'Смуги, градієнт', 'Захід сонця, градієнт', 'Україна, градієнт', 'Теплі, градієнт',
  'Холодні, градієнт', 'Гарячі, градієнт', 'Рожеві, градієнт', 'Кібер, градієнт', 'Червоно-білі, градієнт',
  'Вечірка, шум', 'Веселка, шум', 'Смуги, шум', 'Захід сонця, шум', 'Україна, шум', 'Теплі, шум',
  'Холодні, шум', 'Гарячі, шум', 'Рожеві, шум', 'Кібер, шум', 'Червоно-білі, шум',
  // новые эффекты (номера с ACTIVE_PALETTES * 2 в прошивке; страница вшита в прошивку, поэтому списки всегда совпадают)
  'Зірки', 'Бігучі вогні', 'Вогонь', 'Дихання', 'Хвилі по висоті', 'Хвилі від центру',
  'Вогонь v2',
  // Cycle 03 (Pixel Lab): 29-31, effects.ino EXT_EFFECTS2
  'Дихання Pixel Lab', 'Комета вниз', 'Комета вгору',
  'Метеорна заливка',
];

// что значат масштаб и скорость у новых эффектов (у первых 22 - масштаб узора и скорость течения)
const EFFECT_HINTS = {
  22: 'Щільність — скільки іскор одночасно, швидкість — як швидко вони гаснуть.',
  23: 'Масштаб — скільки бігучих вогнів на карті, швидкість — як швидко вони біжать (нижче 128 — у зворотний бік).',
  24: 'Масштаб — розмір язиків полум’я (вони витягнуті вгору), швидкість — як швидко вони піднімаються (нижче 128 — полум’я тече вниз). Низ гірлянди — там, де Y на карті більший.',
  25: 'Масштаб — різниця фаз по карті (0 — усі дихають одночасно), швидкість — частота дихання.',
  26: 'Масштаб — скільки хвиль по висоті, швидкість — як швидко вони йдуть (нижче 128 — у зворотний бік).',
  27: 'Масштаб — скільки кілець від центру карти, швидкість — як швидко вони розходяться (нижче 128 — до центру).',
  28: 'Вогонь із налаштуваннями форми та кольору. Масштаб і швидкість — як у «Вогню». Ковпак — наскільки полум’я гасне до країв і вгорі, іскри — жаринки, що вилітають над полум’ям (кольору найгарячішого рівня), тремтіння — дрібне швидке дрижання. Нижче — кольори шести рівнів жару. Ці налаштування зберігаються на гірлянді окремо й у сцени не входять.',
  29: 'Дихання з прямою швидкістю (0 — найповільніше, 255 — найшвидше, без зупинки посередині шкали). Напрямку немає.',
  30: 'Метеори згори вниз перефарбовують гірлянду. Хвіст — довжина світіння, швидкість — швидкість польоту (менше 128 — у зворотний бік).',
  31: 'Метеори знизу вгору перефарбовують гірлянду. Хвіст — довжина світіння, швидкість — швидкість польоту.',
  32: 'Два метеори один за одним по колу, кожен зафарбовує гірлянду новим кольором. Хвіст — довжина світіння, швидкість менше 128 — у зворотний бік.',
};

// ---- реестр эффектов (Cycle 03, зеркало firmware/effects.ino EFFECT_REGISTRY): категория + маска
// параметров по стабильному id. Источника правды для вебUI на устройстве нет (API не отдаёт реестр) -
// список поддерживается руками и должен меняться вместе с EFFECT_REGISTRY в прошивке.
const EFF_CAT = { GRADIENT: 0, NOISE: 1, SPARKLE: 2, CHASE: 3, FIRE: 4, WAVE: 5, BREATH: 6, COMET: 7 };
const CATEGORY_NAMES = {
  [EFF_CAT.GRADIENT]: 'Градієнт', [EFF_CAT.NOISE]: 'Шум', [EFF_CAT.SPARKLE]: 'Мерехтіння',
  [EFF_CAT.CHASE]: 'Бігучі вогні', [EFF_CAT.FIRE]: 'Вогонь', [EFF_CAT.WAVE]: 'Хвилі',
  [EFF_CAT.BREATH]: 'Дихання', [EFF_CAT.COMET]: 'Комета',
};
const PARAM = { BRIGHTNESS: 0x01, SPEED: 0x02, DIRECTION: 0x04, COLOR2: 0x08, TAIL: 0x10, DENSITY: 0x20, SCALE: 0x40, PALETTE: 0x80 };
const P_GRAD = PARAM.BRIGHTNESS | PARAM.SPEED | PARAM.DIRECTION | PARAM.SCALE | PARAM.PALETTE;
const EFFECT_META = [
  ...Array(11).fill({ cat: EFF_CAT.GRADIENT, mask: P_GRAD }),
  ...Array(11).fill({ cat: EFF_CAT.NOISE, mask: P_GRAD }),
  { cat: EFF_CAT.SPARKLE, mask: PARAM.BRIGHTNESS | PARAM.SPEED | PARAM.DENSITY | PARAM.PALETTE },              // 22 FX_TWINKLE
  { cat: EFF_CAT.CHASE, mask: P_GRAD },                                                                        // 23 FX_CHASE
  { cat: EFF_CAT.FIRE, mask: PARAM.BRIGHTNESS | PARAM.SPEED | PARAM.DIRECTION | PARAM.SCALE },                 // 24 FX_FIRE
  { cat: EFF_CAT.BREATH, mask: PARAM.BRIGHTNESS | PARAM.SPEED | PARAM.SCALE | PARAM.PALETTE },                 // 25 FX_BREATH
  { cat: EFF_CAT.WAVE, mask: P_GRAD },                                                                         // 26 FX_WAVE_Y
  { cat: EFF_CAT.WAVE, mask: P_GRAD },                                                                         // 27 FX_WAVE_R
  { cat: EFF_CAT.FIRE, mask: PARAM.BRIGHTNESS | PARAM.SPEED | PARAM.DIRECTION | PARAM.SCALE },                 // 28 FIRE2_EFF
  { cat: EFF_CAT.BREATH, mask: PARAM.BRIGHTNESS | PARAM.SPEED | PARAM.PALETTE },                               // 29 FX2_PULSE
  { cat: EFF_CAT.COMET, mask: PARAM.BRIGHTNESS | PARAM.SPEED | PARAM.DIRECTION | PARAM.TAIL | PARAM.PALETTE }, // 30 FX2_COMET_DOWN
  { cat: EFF_CAT.COMET, mask: PARAM.BRIGHTNESS | PARAM.SPEED | PARAM.DIRECTION | PARAM.TAIL | PARAM.PALETTE }, // 31 FX2_COMET_UP
  { cat: EFF_CAT.COMET, mask: PARAM.BRIGHTNESS | PARAM.SPEED | PARAM.DIRECTION | PARAM.TAIL | PARAM.PALETTE }, // 32 METEOR_EFF
];

const effMeta = (n) => EFFECT_META[n] || EFFECT_META[0];
// подпись общего ползунка scale/tail/density у эффекта; null - у этого эффекта такого параметра нет (ползунок скрывается)
function effScaleLabel(n) {
  const mask = effMeta(n).mask;
  if (mask & PARAM.TAIL) return 'Хвіст';
  if (mask & PARAM.DENSITY) return 'Щільність';
  if (mask & PARAM.SCALE) return 'Масштаб';
  return null;
}
const effHasDirection = (n) => !!(effMeta(n).mask & PARAM.DIRECTION);
const effHasPalette = (n) => !!(effMeta(n).mask & PARAM.PALETTE);

// короткое описание для каталога: палитра у градиента/шума, иначе первая часть подсказки эффекта
function effectShortDesc(n) {
  if (n <= 10) return 'Градієнт, палітра «' + EFFECT_NAMES[n].replace(/, градієнт$/, '') + '»';
  if (n <= 21) return 'Шум, палітра «' + EFFECT_NAMES[n].replace(/, шум$/, '') + '»';
  const hint = EFFECT_HINTS[n] || '';
  return hint.split('.')[0] + (hint.includes('.') ? '.' : '') || CATEGORY_NAMES[effMeta(n).cat];
}

const $ = (id) => document.getElementById(id);

// имена параметров в сообщениях об ошибках (прошивка отвечает {"error":"<параметр>"})
const FIELD_NAMES = {
  ledAm: 'кількість світлодіодів', power: 'живлення', bright: 'яскравість', auto: 'автозміна', rnd: 'випадковий порядок',
  period: 'період зміни', offOn: 'таймер вимкнення', offMin: 'хвилини до вимкнення', maxMa: 'ліміт струму',
  n: 'номер ефекту', fav: 'обране', scale: 'масштаб', speed: 'швидкість', show: 'показ ефекту', shape: 'ковпак', sparks: 'іскри', flicker: 'тремтіння', lv: 'рівень кольору', reset: 'скидання кольорів', order: 'порядок кольорів', r: 'червоний', g: 'зелений', b: 'синій',
  tz: 'часовий пояс', lat: 'широта', lon: 'довгота', days: 'дні тижня', onT: 'тип увімкнення', offT: 'тип вимкнення',
  onV: 'час або зміщення увімкнення', offV: 'час або зміщення вимкнення', unix: 'час',
  token: 'токен (8–32 символи: латиниця, цифри, . _ ~ -)', udpLock: 'блокування керування через UDP',
  i: 'номер зони', start: 'перший світлодіод', end: 'останній світлодіод', en: 'увімкнена', eff: 'ефект зони',
  mode: 'режим показу', rev: 'напрямок', useColor: 'свій колір',
  k: 'номер слота плейлиста', dur: 'тривалість, с (0–255)', ref: 'цільова зона', from: 'початкова зона', to: 'зона призначення', preset: 'пресет',
  target: 'ціль перевірки', a: 'номер світлодіода', color: 'колір перевірки', step: 'крок, мс', pct: 'яскравість перевірки', seg: 'ділянка', segA: 'ділянки для чергування', led: 'номер світлодіода', action: 'дія перевірки', ans: 'відповідь',
};
// не относящиеся к параметрам коды ошибок прошивки
const ERROR_TEXT = {
  forbidden: 'Пристрій відхилив запит',
  count: 'Кількість світлодіодів змінилася, дані перезавантажено. Повтори зміну',
  xy: 'Некоректні координати',
  fs: 'Не вдалося записати у флеш-пам’ять гірлянди',
  empty: 'Це місце порожнє',
  slot: 'Неприпустиме місце для сцени',
  name: 'Неприпустима назва',
  i: 'Неприпустимий номер: такого світлодіода, зони чи ділянки вже немає',
  off: 'Неприпустимий запит підсвічування',
  'not found': 'Пристрій не знає такого запиту (застаріла прошивка?)',
  'ota-closed': 'Вікно оновлення закрите. Натисни кнопку на гірлянді три рази поспіль',
  auth: 'Потрібен токен доступу',
  locked: 'Забагато невдалих спроб із цього пристрою. Зачекай хвилину',
  window: 'Вікно закрите: натисни кнопку на гірлянді три рази поспіль',
  update: 'Гірлянда відхилила файл: прошивка не підходить або не вміщується',
  range: 'Діапазон перетинається з іншим, виходить за межу світлодіодів або вільних місць немає',
};
function describeError(code, status) {
  if (ERROR_TEXT[code]) return ERROR_TEXT[code];
  if (FIELD_NAMES[code]) return 'Неприпустиме значення: ' + FIELD_NAMES[code];
  return code || ('Помилка ' + status);
}

// ---------- запросы к устройству ----------
// Все изменяющие запросы несут заголовок X-Requested-With: чужая страница в браузере не сможет
// отправить такой запрос без CORS-предзапроса, на который устройство не отвечает (защита от CSRF).
// Токен доступа (если защита включена) хранится в браузере и уходит в заголовке X-GT-Token.
const TOKEN_KEY = 'gt-token';
const tokenGet = () => { try { return localStorage.getItem(TOKEN_KEY) || ''; } catch (e) { return ''; } };
const tokenSet = (t) => { try { localStorage.setItem(TOKEN_KEY, t); } catch (e) { /* без хранилища токен придётся вводить заново */ } };
const tokenClear = () => { try { localStorage.removeItem(TOKEN_KEY); } catch (e) { /* ничего */ } };
const guardUi = { needed: false, started: false, saving: false };   // saving - идёт сохранение нового токена с этой страницы

// ждём конца сохранения токена (до 3 с), чтобы повторить запрос уже с новым токеном
async function guardSettled() {
  for (let i = 0; i < 30 && guardUi.saving; i++) await new Promise((resolve) => setTimeout(resolve, 100));
}

const api = {
  async call(method, path, params, body) {
    if (guardUi.needed && path !== '/api/auth') {   // вход не выполнен: пока не вводят токен, запросы не уходят (неверные считаются попытками подбора)
      const e = new Error(describeError('auth'));
      e.code = 'auth';
      throw e;
    }
    for (let attempt = 0; ; attempt++) {
      const opt = { method, headers: { 'X-Requested-With': 'GyverTwink' } };
      const tok = tokenGet();
      if (tok) opt.headers['X-GT-Token'] = tok;
      let url = path;
      if (params) {
        const qs = new URLSearchParams(params).toString();
        if (method === 'POST' && body === undefined) {
          opt.body = qs;
          opt.headers['Content-Type'] = 'application/x-www-form-urlencoded';
        } else {
          url += '?' + qs;
        }
      }
      if (body !== undefined) {
        opt.body = body;
        opt.headers['Content-Type'] = 'text/plain';
      }
      const r = await fetch(url, opt);
      let data = {};
      try { data = await r.json(); } catch (e) { /* не JSON */ }
      if (!r.ok) {
        // токен только что сменили с этой страницы, а запрос (например, плановый опрос) ушёл ещё со старым: повторяем один раз
        // с новым, а не показываем окно входа
        if (data.error === 'auth' && attempt === 0 && (guardUi.saving || tokenGet() !== tok)) {
          await guardSettled();
          continue;
        }
        if (data.error === 'auth') guardNeeded();
        const err = new Error(describeError(data.error, r.status));
        err.code = data.error;
        throw err;
      }
      return data;
    }
  },
  get(path, params) { return this.call('GET', path, params); },
  post(path, params, body) { return this.call('POST', path, params, body); },
};

let toastTimer = 0;
function toast(msg, good) {
  const t = $('toast');
  t.textContent = msg;
  t.classList.toggle('good', !!good);
  t.classList.add('show');
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => t.classList.remove('show'), 3500);
}

function debounced(fn, ms) {
  let t = 0;
  let last = [];
  return (...a) => {
    last = a;
    clearTimeout(t);
    t = setTimeout(() => fn(...last), ms);
  };
}

// элементы, которые пользователь сейчас двигает: опрос состояния их не трогает
const busy = new Set();
function trackBusy(el) {
  el.addEventListener('pointerdown', () => busy.add(el.id));
  el.addEventListener('focus', () => busy.add(el.id));
  const free = () => busy.delete(el.id);
  el.addEventListener('change', free);
  el.addEventListener('blur', free);
  el.addEventListener('pointerup', () => setTimeout(free, 300));
}

// ---------- состояние ----------
let st = null;

function setConn(ok) {
  const c = $('conn');
  c.className = ok ? 'ok' : 'bad';
  c.textContent = ok ? 'на зв’язку' : 'немає зв’язку';
}

// force: после ошибки вернуть в поле значение устройства, даже если оно в фокусе
function setVal(id, v, force) {
  const el = $(id);
  if (!force && (busy.has(id) || document.activeElement === el)) return;
  if (el.type === 'checkbox') el.checked = !!v;
  else el.value = v;
}

function render(force) {
  if (!st) return;
  const p = $('power');
  p.textContent = st.power ? 'Увімкнено' : 'Вимкнено';
  p.classList.toggle('off', !st.power);
  setVal('bright', st.bright, force);
  $('bright-val').textContent = $('bright').value;
  setVal('auto', st.auto, force);
  setVal('rnd', st.rnd, force);
  $('period').max = Math.max(10, st.period);
  setVal('period', st.period, force);
  $('period-val').textContent = $('period').value;
  setVal('offOn', st.offOn, force);
  setVal('offMin', st.offMin, force);
  $('ledAm').max = st.ledMax;
  setVal('ledAm', st.ledAm, force);
  setVal('maxMa', st.maxMa, force);
  setVal('colorOrder', st.order, force);
  $('cur').textContent = st.cur + '. ' + EFFECT_NAMES[st.cur];
  $('foot').textContent = 'Прошивка ' + st.fw + ' · вільно ' + Math.round(st.heap / 1024) + ' КБ';
  markCurrentEffect();
  renderDiag();
}

// ---------- диагностика (компактная, на вкладке «Управление») ----------
// Показывает то, что реально отдаёт API (/api/state): прошивка, свободная RAM, число светодиодов,
// текущий эффект, порядок цветов, режим зон. FPS/время кадра/пропущенные кадры/uptime/причина
// перезагрузки/платформа/протокол сейчас по API не передаются - см. docs/AGENT5_WEBUI_REPORT.md.
const DIAG_ORDER_NAMES = ['RGB', 'RBG', 'GRB', 'GBR', 'BRG', 'BGR'];

function renderDiag() {
  if (!st || !$('diagAuto').checked) return;   // выключенное автообновление оставляет последние показанные значения
  $('diagFw').textContent = st.fw;
  $('diagHeap').textContent = Math.round(st.heap / 1024) + ' КБ';
  $('diagLed').textContent = st.ledAm;
  $('diagEff').textContent = st.cur + '. ' + (EFFECT_NAMES[st.cur] || '?');
  $('diagOrder').textContent = DIAG_ORDER_NAMES[st.order] || st.order;
  $('diagZones').textContent = st.zonesMode === 1 ? 'Зони' : 'Спільний ефект';
}

async function refresh(force) {
  if (guardUi.needed) return;
  try {
    st = await api.get('/api/state');
    setConn(true);
    render(force);
    spiralInfo();   // число светодиодов могло измениться (S в подсказке схемы)
    hexInfo();
    if ($('tab-strip').classList.contains('active')) stripRender();
  } catch (e) {
    setConn(false);
  }
}

async function setParams(params) {
  try {
    st = await api.post('/api/set', params);
    setConn(true);
    render();
  } catch (e) {
    toast(e.message);
    busy.clear();
    refresh(true);
  }
}

// ---------- вкладка «Управление» ----------
function initControl() {
  $('power').addEventListener('click', () => setParams({ power: st && st.power ? 0 : 1 }));
  $('diagAuto').addEventListener('change', renderDiag);
  $('next').addEventListener('click', async () => {
    try { st = await api.post('/api/next'); render(); } catch (e) { toast(e.message); }
  });

  for (const [id, key] of [['bright', 'bright'], ['period', 'period']]) {
    const el = $(id);
    trackBusy(el);
    const send = debounced((v) => setParams({ [key]: v }), 70);
    el.addEventListener('input', () => {
      $(id + '-val').textContent = el.value;
      send(el.value);
    });
  }
  for (const [id, key] of [['auto', 'auto'], ['rnd', 'rnd'], ['offOn', 'offOn']]) {
    $(id).addEventListener('change', () => setParams({ [key]: $(id).checked ? 1 : 0 }));
  }
  $('colorOrder').addEventListener('change', () => setParams({ order: $('colorOrder').value }));
  for (const [id, key] of [['offMin', 'offMin'], ['ledAm', 'ledAm'], ['maxMa', 'maxMa']]) {
    const el = $(id);
    trackBusy(el);
    el.addEventListener('change', () => {
      if (el.value === '') { refresh(true); return; }
      if (key === 'ledAm') setLedAmount(el.value);
      else setParams({ [key]: el.value });
    });
  }
}

// ---------- вкладка «Эффекты» ----------
let selEff = -1;
const EFF_RECENT_KEY = 'gt-eff-recent';
const EFF_RECENT_MAX = 8;
const effFavCache = {};   // n -> fav (из последних ответов /api/effect; дополняется предзагрузкой для фильтра «Избранное»)
let effFavLoaded = false;
let effFavLoading = false;
let effListFilter = 'all';   // 'all' | 'fav' | 'recent'

function effRecentGet() {
  try { return JSON.parse(localStorage.getItem(EFF_RECENT_KEY) || '[]'); } catch (e) { return []; }
}
function effRecentPush(n) {
  const list = effRecentGet().filter((v) => v !== n);
  list.unshift(n);
  try { localStorage.setItem(EFF_RECENT_KEY, JSON.stringify(list.slice(0, EFF_RECENT_MAX))); } catch (e) { /* без хранилища просто не запоминаем */ }
}

// предзагрузка «избранного» для фильтра каталога: запросы по очереди, веб-сервер гирлянды обслуживает по одному
async function loadEffectFavorites() {
  if (effFavLoaded || effFavLoading) return;
  effFavLoading = true;
  renderEffectList();
  try {
    for (let n = 0; n < EFFECT_NAMES.length; n++) effFavCache[n] = !!(await api.get('/api/effect', { n })).fav;
    effFavLoaded = true;
  } catch (e) { /* не критично: фильтр «Избранное» дополнится при следующем открытии вкладки */ }
  effFavLoading = false;
  renderEffectList();
}

function markCurrentEffect() {
  if (!st) return;
  for (const b of document.querySelectorAll('#effList button')) {
    b.classList.toggle('cur', Number(b.dataset.n) === st.cur);
  }
}

// каталог эффектов: поиск, категория, быстрые фильтры «Все/Избранное/Недавние»
function renderEffectList() {
  const q = $('effSearch').value.trim().toLowerCase();
  const cat = $('effCat').value;
  const recent = effRecentGet();
  const list = $('effList');
  list.textContent = '';
  let shown = 0;
  EFFECT_NAMES.forEach((name, n) => {
    if (cat !== '' && effMeta(n).cat !== Number(cat)) return;
    if (q && !(String(n).includes(q) || name.toLowerCase().includes(q))) return;
    if (effListFilter === 'fav' && !effFavCache[n]) return;
    if (effListFilter === 'recent' && !recent.includes(n)) return;
    shown++;
    const li = document.createElement('li');
    const b = document.createElement('button');
    b.id = 'eff-' + n;
    b.dataset.n = n;
    b.append(n + '. ' + name);
    const desc = document.createElement('span');
    desc.className = 'eff-desc';
    desc.textContent = effectShortDesc(n);
    b.appendChild(desc);
    b.classList.toggle('sel', n === selEff);
    if (st) b.classList.toggle('cur', n === st.cur);
    b.addEventListener('click', () => selectEffect(n));
    li.appendChild(b);
    list.appendChild(li);
  });
  $('effListEmpty').hidden = shown > 0 || (effListFilter === 'fav' && effFavLoading);
  $('effListInfo').textContent = effListFilter === 'fav' && effFavLoading ? 'Завантажую обране…' : 'Показано: ' + shown + ' з ' + EFFECT_NAMES.length + '.';
}

function fillEffect(e) {
  const favChanged = effFavCache[e.n] !== !!e.fav;
  effFavCache[e.n] = !!e.fav;
  if (favChanged && effListFilter === 'fav') renderEffectList();
  $('effName').textContent = e.n + '. ' + EFFECT_NAMES[e.n];
  $('effHint').textContent = EFFECT_HINTS[e.n] || '';
  $('effFav').checked = !!e.fav;
  const scaleLabel = effScaleLabel(e.n);
  $('effScaleRow').hidden = !scaleLabel;
  if (scaleLabel) $('effScale-label').textContent = scaleLabel;
  $('effScale').value = e.scale;
  $('effScale-val').textContent = e.scale;
  $('effSpeed').value = e.speed;
  $('effSpeed-val').textContent = e.speed;
  $('meteorBox').hidden = e.interval === undefined;
  if (e.interval !== undefined) meteorFill(e);
  const fire2 = e.shape !== undefined;   // у «Огня v2» есть ещё четыре настройки формы
  $('fire2Box').hidden = !fire2;
  if (fire2) {
    for (const [id, key] of FIRE2_SLIDERS) {
      if (busy.has(id)) continue;
      $(id).value = e[key];
      $(id + '-val').textContent = e[key];
    }
    fire2Cols = hexToCols(e.cols);
    fire2Draw();
  }
}

const METEOR_COLORS = 6;
let meteorColors = [];

// интервал и цвета эффектов 30 и 31; colors - строка rrggbb подряд, пустая - радуга
function meteorFill(e) {
  if (!busy.has('effInterval')) {
    $('effInterval').value = e.interval;
    $('effInterval-val').textContent = e.interval;
  }
  meteorColors = e.colors.match(/.{6}/g) || [];
  $('meteorColorsInfo').textContent = meteorColors.length ? 'Метеори чергують ці кольори.' : 'Зараз веселка. Додай свої кольори, щоб метеори їх чергували.';
  $('meteorAdd').disabled = meteorColors.length >= METEOR_COLORS;
  $('meteorColors').replaceChildren(...meteorColors.map((hex, k) => {
    const input = document.createElement('input');
    input.type = 'color';
    input.value = '#' + hex;
    input.setAttribute('aria-label', 'Колір ' + (k + 1));
    input.addEventListener('change', () => {
      meteorColors[k] = input.value.slice(1);
      editEffect({ colors: meteorColors.join('') });
    });
    return input;
  }));
}

// цвета шести уровней жара «Огня v2»: строка rrggbb по уровням <-> массив [r, g, b]
function hexToCols(hex) {
  const out = [];
  for (let l = 0; l < FIRE2_LEVELS; l++) out.push([0, 1, 2].map((c) => parseInt(hex.substr(l * 6 + c * 2, 2), 16) || 0));
  return out;
}

const FIRE2_LEVELS = 6;
let fire2Cols = hexToCols('');
let fire2Level = 0;

// перерисовать кнопки уровней, полоску-образец градиента и ползунки выбранного уровня
function fire2Draw() {
  const css = (c) => 'rgb(' + c[0] + ',' + c[1] + ',' + c[2] + ')';
  document.querySelectorAll('#fire2Levels button').forEach((b, l) => {
    b.style.background = css(fire2Cols[l]);
    b.classList.toggle('sel', l === fire2Level);
  });
  $('fire2Bar').style.background = 'linear-gradient(to right, ' + fire2Cols.map(css).join(', ') + ')';
  ['effR', 'effG', 'effB'].forEach((id, c) => {
    if (busy.has(id)) return;
    $(id).value = fire2Cols[fire2Level][c];
    $(id + '-val').textContent = fire2Cols[fire2Level][c];
  });
  $('fire2LevelName').textContent = 'Рівень ' + (fire2Level + 1) + ' з ' + FIRE2_LEVELS + (fire2Level === 0 ? ' (найхолодніший)' : fire2Level === FIRE2_LEVELS - 1 ? ' (найгарячіший)' : '');
}

const FIRE2_SLIDERS = [['effShape', 'shape'], ['effSparks', 'sparks'], ['effFlicker', 'flicker']];

async function selectEffect(n) {
  selEff = n;
  effRecentPush(n);
  for (const b of document.querySelectorAll('#effList button')) b.classList.toggle('sel', Number(b.dataset.n) === n);
  $('effEditor').hidden = false;
  $('effEditor').scrollIntoView({ behavior: 'smooth', block: 'nearest' });
  try {
    // show=1: прошивка делает этот эффект текущим
    const e = await api.post('/api/effect', { n, show: 1 });
    if (e.n === selEff) fillEffect(e);
  } catch (e) {
    toast(e.message);
  }
}

async function editEffect(params, n = selEff) {
  if (n < 0 || n !== selEff) return;
  try {
    const e = await api.post('/api/effect', Object.assign({ n, show: 1 }, params));
    if (e.n === selEff && !['effScale', 'effSpeed', 'effInterval', 'effShape', 'effSparks', 'effFlicker', 'effR', 'effG', 'effB'].some((id) => busy.has(id))) fillEffect(e);
  } catch (e) {
    toast(e.message);
  }
}

function initEffects() {
  renderEffectList();
  $('effSearch').addEventListener('input', renderEffectList);
  $('effCat').addEventListener('change', renderEffectList);
  for (const chip of document.querySelectorAll('#effFilters .chip')) {
    chip.addEventListener('click', () => {
      effListFilter = chip.dataset.filter;
      for (const c of document.querySelectorAll('#effFilters .chip')) c.classList.toggle('active', c === chip);
      if (effListFilter === 'fav') loadEffectFavorites();
      renderEffectList();
    });
  }
  document.addEventListener('gt-tab', (e) => { if (e.detail === 'effects') loadEffectFavorites(); });
  $('effFav').addEventListener('change', () => editEffect({ fav: $('effFav').checked ? 1 : 0 }));
  $('meteorAdd').addEventListener('click', () => editEffect({ colors: meteorColors.concat(['ff0000', '00ff00', '0000ff', 'ffff00', 'ff00ff', '00ffff'][meteorColors.length]).join('') }));
  $('meteorReset').addEventListener('click', () => editEffect({ colors: '' }));
  for (const [id, key] of [['effScale', 'scale'], ['effSpeed', 'speed'], ['effInterval', 'interval']]) {
    const el = $(id);
    trackBusy(el);
    const send = debounced((v, n) => editEffect({ [key]: v }, n), 70);
    el.addEventListener('input', () => {
      $(id + '-val').textContent = el.value;
      send(el.value, selEff);
    });
  }
  for (const [id, key] of FIRE2_SLIDERS) {
    const el = $(id);
    trackBusy(el);
    const send = debounced((v, n) => editEffect({ [key]: v }, n), 70);
    el.addEventListener('input', () => {
      $(id + '-val').textContent = el.value;
      send(el.value, selEff);
    });
  }
  $('fire2Reset').addEventListener('click', async () => {
    if (!window.confirm('Повернути типові кольори полум’я (як на фото багаття)?')) return;
    await editEffect({ reset: 1 });
  });
  // цвета уровней: выбираешь уровень - три ползунка RGB; движение сразу уходит на гирлянду (она показывает этот эффект)
  const lvBox = $('fire2Levels');
  for (let l = 0; l < FIRE2_LEVELS; l++) {
    const b = document.createElement('button');
    b.id = 'fire2Lv' + l;
    b.type = 'button';
    b.textContent = String(l + 1);
    b.addEventListener('click', () => { fire2Level = l; fire2Draw(); });
    lvBox.appendChild(b);
  }
  // отправка с задержкой у каждого уровня своя: быстрый переход на другой уровень не должен терять последнее движение предыдущего
  const sendCol = Array.from({ length: FIRE2_LEVELS }, () => debounced((lv, r, g, b) => editEffect({ lv, r, g, b }), 60));
  ['effR', 'effG', 'effB'].forEach((id, c) => {
    const el = $(id);
    trackBusy(el);
    el.addEventListener('input', () => {
      fire2Cols[fire2Level][c] = Number(el.value);
      $(id + '-val').textContent = el.value;
      fire2Draw();
      const col = fire2Cols[fire2Level];
      sendCol[fire2Level](fire2Level, col[0], col[1], col[2]);
    });
  });
}

// ---------- вкладка «Сцены» ----------
let sceneData = { max: 8, scenes: [] };
const SCENE_NAME_BYTES = 16;   // как в прошивке: в UTF-8 русская буква занимает 2 байта

// обрезать строку до n байт UTF-8 по границе символа
function fitBytes(str, n) {
  const enc = new TextEncoder();
  let out = '';
  let used = 0;
  for (const ch of str) {
    const len = enc.encode(ch).length;
    if (used + len > n) break;
    out += ch;
    used += len;
  }
  return out;
}

function renderScenes() {
  const list = $('sceneList');
  list.textContent = '';
  for (const s of sceneData.scenes) {
    const li = document.createElement('li');
    const name = document.createElement('span');
    name.className = 'name';
    name.textContent = s.name + (s.map ? ' · схема ' + s.map : '');
    const apply = document.createElement('button');
    apply.className = 'apply';
    apply.textContent = 'Застосувати';
    apply.dataset.act = 'load';
    apply.addEventListener('click', () => sceneLoad(s));
    const over = document.createElement('button');
    over.textContent = 'Перезаписати';
    over.dataset.act = 'overwrite';
    over.addEventListener('click', () => sceneSave(s.i, s.name));
    const del = document.createElement('button');
    del.textContent = 'Видалити';
    del.dataset.act = 'delete';
    del.addEventListener('click', () => sceneDelete(s));
    li.append(name, apply, over, del);
    list.appendChild(li);
  }
  $('sceneEmpty').hidden = sceneData.scenes.length > 0;
}

async function loadScenes() {
  try {
    sceneData = await api.get('/api/scenes');
    renderScenes();
  } catch (e) {
    toast(e.message);
  }
}

async function sceneSave(slot, name) {
  try {
    sceneData = await api.post('/api/scenes/save', { slot, name, map: $('sceneMap').checked ? 1 : 0 });
    renderScenes();
    toast('Збережено: ' + name, true);
  } catch (e) {
    toast(e.message);
  }
}

async function sceneLoad(s) {
  try {
    st = await api.post('/api/scenes/load', { slot: s.i });
    effFavLoaded = false;   // сцена вернула и «избранное» эффектов
    render(true);
    if (s.map) {
      // сцена вернула и схему светодиодов: карта на странице больше не та (правки, не записанные на гирлянду, отбрасываются)
      coordsClearUnder();
      coordsZoomFit();
      await coordsLoad();
      spiralInfo();
      hexInfo();
    }
    toast('Застосовано сцену «' + s.name + '»' + (s.map ? ' (схема: ' + s.map + ' світлодіодів)' : ''), true);
  } catch (e) {
    toast(e.message);
  }
}

async function sceneDelete(s) {
  if (!confirm('Видалити сцену «' + s.name + '»?')) return;
  try {
    sceneData = await api.post('/api/scenes/delete', { slot: s.i });
    renderScenes();
  } catch (e) {
    toast(e.message);
  }
}

function initScenes() {
  const input = $('sceneName');
  input.addEventListener('input', () => {
    const fit = fitBytes(input.value, SCENE_NAME_BYTES);
    if (fit !== input.value) input.value = fit;
  });
  $('sceneSave').addEventListener('click', () => {
    const name = input.value.trim();
    if (!name) { toast('Введи назву сцени'); return; }
    const used = new Set(sceneData.scenes.map((s) => s.i));
    let slot = -1;
    for (let i = 0; i < sceneData.max; i++) if (!used.has(i)) { slot = i; break; }
    if (slot < 0) { toast('Немає вільних місць: видали непотрібну сцену'); return; }
    sceneSave(slot, name).then(() => { input.value = ''; });
  });
  document.addEventListener('gt-tab', (e) => { if (e.detail === 'scenes') loadScenes(); });
}

// ---------- вкладка «Зоны» ----------
let zonesData = { mode: 0, max: 0, count: 0, zones: [] };
let zoneEditIdx = -1;   // -1 - редактор закрыт или новая зона
let zoneHlOn = false;

const ZONE_HUE = (i) => 'hsl(' + Math.round((i * 67) % 360) + ',65%,50%)';

function zoneFields(z) {
  return {
    name: $('zName').value.trim(),
    start: Number($('zStart').value) - 1,
    end: Number($('zEnd').value) - 1,
    en: $('zEn').checked ? 1 : 0,
    eff: $('zEff').value,
    bright: $('zBright').value,
    speed: $('zSpeed').value,
    scale: $('zScale').value,
    rev: $('zRev').checked ? 1 : 0,
    useColor: $('zUseColor').checked ? 1 : 0,
    r: $('zR').value,
    g: $('zG').value,
    b: $('zB').value,
  };
}

function renderZoneMap() {
  const box = $('zMap');
  box.textContent = '';
  const total = st ? st.ledAm : 0;
  if (!total) { $('zMapInfo').textContent = 'Кількість світлодіодів ще не отримано з гірлянди.'; return; }
  let pos = 0;
  zonesData.zones.forEach((z, i) => {
    if (z.start > pos) {
      const gap = document.createElement('div');
      gap.className = 'gap';
      gap.style.flex = (z.start - pos) + ' 0 0';
      box.appendChild(gap);
    }
    const seg = document.createElement('div');
    seg.className = 'seg';
    seg.style.flex = (z.end - z.start + 1) + ' 0 0';
    seg.style.background = z.en ? ZONE_HUE(i) : 'var(--muted)';
    seg.title = z.name + ' (' + (z.start + 1) + '–' + (z.end + 1) + ')';
    box.appendChild(seg);
    pos = z.end + 1;
  });
  if (pos < total) {
    const gap = document.createElement('div');
    gap.className = 'gap';
    gap.style.flex = (total - pos) + ' 0 0';
    box.appendChild(gap);
  }
  $('zMapInfo').textContent = 'Усього світлодіодів: ' + total + ', у зонах: ' + zonesData.zones.reduce((a, z) => a + (z.end - z.start + 1), 0) + '.';
}

function renderZoneList() {
  const list = $('zoneList');
  list.textContent = '';
  zonesData.zones.forEach((z, i) => {
    const li = document.createElement('li');
    const name = document.createElement('span');
    name.className = 'name' + (z.en ? '' : ' off');
    name.innerHTML = '';
    name.append(z.name + (z.en ? '' : ' (вимкнена)') + ' ');
    const range = document.createElement('span');
    range.className = 'range';
    range.textContent = (z.start + 1) + '–' + (z.end + 1);
    name.appendChild(range);
    const edit = document.createElement('button');
    edit.className = 'edit';
    edit.textContent = 'Змінити';
    edit.addEventListener('click', () => openZoneEditor(i));
    const del = document.createElement('button');
    del.textContent = 'Видалити';
    del.addEventListener('click', () => deleteZone(i));
    li.append(name, edit, del);
    list.appendChild(li);
  });
  $('zoneEmpty').hidden = zonesData.zones.length > 0;
  renderZoneMap();
}

async function loadZones() {
  try {
    zonesData = await api.get('/api/zones');
    setVal('zMode', zonesData.mode === 1, true);
    renderZoneList();
  } catch (e) {
    toast(e.message);
  }
}

function updateZoneScaleLabel() {
  const n = Number($('zEff').value);
  const label = effScaleLabel(n);
  $('zScaleRow').hidden = !label;
  if (label) $('zScale-label').textContent = label;
  const palette = effHasPalette(n);
  $('zUseColorRow').hidden = !palette;
  $('zColorBox').hidden = !palette || !$('zUseColor').checked;
}

function openZoneEditor(idx) {
  zoneEditIdx = idx;
  const z = idx >= 0 ? zonesData.zones[idx] : { name: '', start: 0, end: 0, en: 1, eff: 0, bright: 255, speed: 150, scale: 50, rev: 0, useColor: 0, r: 255, g: 255, b: 255 };
  $('zoneEditorTitle').textContent = idx >= 0 ? 'Зона: ' + z.name : 'Нова зона';
  $('zName').value = z.name;
  $('zStart').value = z.start + 1;
  $('zEnd').value = z.end + 1;
  $('zEn').checked = !!z.en;
  $('zEff').value = z.eff;
  $('zBright').value = z.bright; $('zBright-val').textContent = z.bright;
  $('zSpeed').value = z.speed; $('zSpeed-val').textContent = z.speed;
  $('zScale').value = z.scale; $('zScale-val').textContent = z.scale;
  $('zRev').checked = !!z.rev;
  $('zUseColor').checked = !!z.useColor;
  updateZoneScaleLabel();
  $('zR').value = z.r; $('zR-val').textContent = z.r;
  $('zG').value = z.g; $('zG-val').textContent = z.g;
  $('zB').value = z.b; $('zB-val').textContent = z.b;
  $('zHint').textContent = '';
  $('zDelete').hidden = idx < 0;
  $('zoneEditor').hidden = false;
  $('zoneEditor').scrollIntoView({ behavior: 'smooth', block: 'start' });
  if (idx >= 0) {
    plOvOpen.clear();
    plData = null;
    $('plCard').hidden = true;
    plLoadPresets();
    plFillZoneSelect($('plCopyTo'), idx, 'Вибери зону');
    plLoad(idx);
  } else {
    $('plCard').hidden = true;
    plData = null;
  }
}

function closeZoneEditor() {
  if (zoneHlOn) { api.post('/api/zones/highlight', { off: 1 }).catch(() => {}); zoneHlOn = false; }
  zoneEditIdx = -1;
  $('zoneEditor').hidden = true;
  $('plCard').hidden = true;
  plData = null;
}

async function saveZone() {
  const f = zoneFields();
  if (zoneEditIdx < 0 && !f.name) { $('zHint').textContent = 'Введи назву зони'; return; }
  const params = Object.assign({}, f);
  if (zoneEditIdx >= 0) params.i = zoneEditIdx;
  try {
    zonesData = await api.post('/api/zones', params);
    renderZoneList();
    closeZoneEditor();
    toast('Зону збережено', true);
  } catch (e) {
    $('zHint').textContent = e.message;
  }
}

// ---------- плейлист зоны (Cycle 03): режим, список эффектов, перевизначення, пресеты, копирование ----------
let plData = null;        // последний ответ GET /api/zones/playlist для zoneEditIdx
let plPresets = null;     // кэш GET /api/zones/playlist/presets (один раз за сессию)
const plOvOpen = new Set();   // какие слоты сейчас раскрыты (панель перевизначень), переживает перерисовку

const OV = { BRIGHT: 0x01, SPEED: 0x02, SCALE: 0x04, COLOR: 0x08, DIRECTION: 0x10 };

function fillEffectSelect(sel) {
  sel.textContent = '';
  EFFECT_NAMES.forEach((name, n) => {
    const opt = document.createElement('option');
    opt.value = n;
    opt.textContent = n + '. ' + name;
    sel.appendChild(opt);
  });
}

function plFillZoneSelect(sel, excludeIdx, placeholder) {
  sel.textContent = '';
  if (placeholder) {
    const opt = document.createElement('option');
    opt.value = '';
    opt.textContent = placeholder;
    sel.appendChild(opt);
  }
  zonesData.zones.forEach((z, i) => {
    if (i === excludeIdx) return;
    const opt = document.createElement('option');
    opt.value = i;
    opt.textContent = i + '. ' + z.name;
    sel.appendChild(opt);
  });
}

const PL_MODE_HINT = {
  0: 'Ефект зони береться з першого ефекту списку нижче (якщо він є) або з поля «Ефект» цієї зони.',
  1: 'Зона повністю повторює активний ефект і параметри цільової зони, без власного списку.',
  2: 'Ефекти списку йдуть по колу один за одним, кожен — указаний час.',
  3: 'Щоразу вибирається випадковий ефект списку (не той, що був перед цим).',
  4: 'Перемикається разом із цільовою зоною за її кроками; список ефектів нижче — власний.',
  5: 'Зона вимкнена (чорна), доки не вибрано інший режим.',
};

function plRenderActive() {
  $('plActive').textContent = plData.active + '. ' + (EFFECT_NAMES[plData.active] || '?');
}

// в режиме «Один эффект» прошивка при любом сохранении зоны переписывает первый слот эффектом зоны,
// поэтому поле «Эффект» должно совпадать со слотом
function plSyncZoneEffect() {
  if (plData.mode !== 0 || !plData.count) return;
  $('zEff').value = plData.slots[0].eff;
  updateZoneScaleLabel();
}

async function plLoad(zi) {
  try {
    const data = await api.get('/api/zones/playlist', { i: zi });
    if (zi !== zoneEditIdx) return;
    plData = data;
    $('plCard').hidden = false;
    plRenderHead();
    plRenderSlots();
    plSyncZoneEffect();
  } catch (e) {
    toast(e.message);
  }
}

// «Сейчас играет» меняется по таймеру на гирлянде: опрашиваем, пока открыт редактор зоны
async function plPollActive() {
  const zi = zoneEditIdx;
  if (zi < 0 || !plData || (plData.mode !== 2 && plData.mode !== 3 && plData.mode !== 4) || !$('tab-zones').classList.contains('active')) return;
  try {
    const data = await api.get('/api/zones/playlist', { i: zi });
    if (zi !== zoneEditIdx || !plData) return;
    plData.active = data.active;
    plRenderActive();
  } catch (e) { /* связь пропала: покажет значок */ }
}

// перечитать плейлист после правки и обновить список зон (там тоже показан активный эффект зоны)
async function plReload() {
  if (zoneEditIdx < 0) return;
  await plLoad(zoneEditIdx);
  loadZones();
}

function plRenderHead() {
  $('plMode').value = plData.mode;
  $('plRefRow').hidden = !(plData.mode === 1 || plData.mode === 4);
  plFillZoneSelect($('plRef'), zoneEditIdx, 'Вибери зону');
  $('plRef').value = plData.ref !== zoneEditIdx && plData.ref < zonesData.zones.length ? plData.ref : '';
  $('plModeHint').textContent = (PL_MODE_HINT[plData.mode] || '') + (zonesData.mode === 1 ? '' : ' Зараз увімкнено спільний режим: плейлист запрацює після ввімкнення «Незалежних зон».');
  plRenderActive();
  $('plNext').disabled = !(plData.mode === 2 || plData.mode === 3) || plData.count === 0;
}

async function plSendSlot(k, fields) {
  try {
    await api.post('/api/zones/playlist/slot', Object.assign({ i: zoneEditIdx, k }, fields));
    await plReload();
  } catch (e) {
    toast(e.message);
    plRenderSlots();
  }
}

// ползунок: список слотов не перерисовывается, иначе пропал бы ползунок под пальцем
function plSliderSender(k, field) {
  const zi = zoneEditIdx;
  return debounced(async (v) => {
    try {
      const data = await api.post('/api/zones/playlist/slot', { i: zi, k, [field]: v });
      if (zi !== zoneEditIdx) return;
      plData = data;
      plRenderActive();
    } catch (e) {
      toast(e.message);
    }
  }, 150);
}

function plToggleOvBit(k, bit, on) {
  const cur = plData.slots[k].ovF;
  const next = on ? (cur | bit) : (cur & ~bit);
  plSendSlot(k, { ovF: next });
}

// строка «чекбокс переопределения + ползунок» для яркости/скорости/масштаба слота
function plOvSliderRow(ovBox, k, bit, label, value) {
  const row = document.createElement('div');
  row.className = 'row';
  const cbId = 'plOv' + k + '_' + bit;
  const cb = document.createElement('input');
  cb.type = 'checkbox';
  cb.id = cbId;
  cb.checked = !!(plData.slots[k].ovF & bit);
  const lab = document.createElement('label');
  lab.htmlFor = cbId;
  lab.textContent = label;
  const slider = document.createElement('input');
  slider.type = 'range';
  slider.min = '0';
  slider.max = '255';
  slider.value = value;
  slider.disabled = !cb.checked;
  const val = document.createElement('span');
  val.className = 'val';
  val.textContent = value;
  const field = bit === OV.BRIGHT ? 'ovBright' : bit === OV.SPEED ? 'ovSpeed' : 'ovScale';
  const send = plSliderSender(k, field);
  slider.addEventListener('input', () => { val.textContent = slider.value; send(slider.value); });
  cb.addEventListener('change', () => { slider.disabled = !cb.checked; plToggleOvBit(k, bit, cb.checked); });
  row.append(cb, lab, slider, val);
  ovBox.appendChild(row);
}

function plFillSlotOv(ovBox, k) {
  ovBox.textContent = '';
  const s = plData.slots[k];
  const scaleLabel = effScaleLabel(s.eff);
  plOvSliderRow(ovBox, k, OV.BRIGHT, 'Своя яскравість', s.ovBright);
  plOvSliderRow(ovBox, k, OV.SPEED, 'Своя швидкість', s.ovSpeed);
  if (scaleLabel) plOvSliderRow(ovBox, k, OV.SCALE, 'Свій параметр: ' + scaleLabel.toLowerCase(), s.ovScale);
  if (effHasPalette(s.eff)) {
    const row = document.createElement('div');
    row.className = 'row';
    const cbId = 'plOvColor' + k;
    const cb = document.createElement('input');
    cb.type = 'checkbox';
    cb.id = cbId;
    cb.checked = !!(s.ovF & OV.COLOR);
    const lab = document.createElement('label');
    lab.htmlFor = cbId;
    lab.textContent = 'Свій колір (замість палітри)';
    cb.addEventListener('change', () => plToggleOvBit(k, OV.COLOR, cb.checked));
    row.append(lab, cb);
    ovBox.appendChild(row);
    for (const [ch, label, val0] of [['ovR', 'Червоний', s.ovR], ['ovG', 'Зелений', s.ovG], ['ovB', 'Синій', s.ovB]]) {
      const crow = document.createElement('div');
      crow.className = 'row';
      const clab = document.createElement('label');
      clab.textContent = label;
      const slider = document.createElement('input');
      slider.type = 'range';
      slider.min = '0';
      slider.max = '255';
      slider.value = val0;
      slider.disabled = !cb.checked;
      slider.setAttribute('aria-label', label);
      const cval = document.createElement('span');
      cval.className = 'val';
      cval.textContent = val0;
      const send = plSliderSender(k, ch);
      slider.addEventListener('input', () => { cval.textContent = slider.value; send(slider.value); });
      crow.append(clab, slider, cval);
      ovBox.appendChild(crow);
    }
  }
  if (effHasDirection(s.eff)) {
    const row = document.createElement('div');
    row.className = 'row';
    const cbId = 'plOvDir' + k;
    const cb = document.createElement('input');
    cb.type = 'checkbox';
    cb.id = cbId;
    cb.checked = !!(s.ovF & OV.DIRECTION);
    const lab = document.createElement('label');
    lab.htmlFor = cbId;
    lab.textContent = 'Свій напрямок';
    const sel = document.createElement('select');
    for (const [v, t] of [[1, 'Вперед'], [0, 'Назад']]) {
      const opt = document.createElement('option');
      opt.value = v;
      opt.textContent = t;
      sel.appendChild(opt);
    }
    sel.value = s.ovDir ? 1 : 0;
    sel.disabled = !cb.checked;
    cb.addEventListener('change', () => { sel.disabled = !cb.checked; plToggleOvBit(k, OV.DIRECTION, cb.checked); });
    sel.addEventListener('change', () => plSendSlot(k, { ovDir: sel.value }));
    row.append(lab, sel);
    ovBox.appendChild(row);
  }
}

async function plDeleteSlot(k) {
  if (!confirm('Видалити ефект №' + (k + 1) + ' із плейлиста цієї зони?')) return;
  try {
    await api.post('/api/zones/playlist/slot/delete', { i: zoneEditIdx, k });
    const open = [...plOvOpen].filter((n) => n !== k).map((n) => (n > k ? n - 1 : n));
    plOvOpen.clear();
    open.forEach((n) => plOvOpen.add(n));
    await plReload();
  } catch (e) {
    toast(e.message);
  }
}

function plRenderSlots() {
  const list = $('plSlotList');
  list.textContent = '';
  plData.slots.forEach((s, k) => {
    const li = document.createElement('li');
    const head = document.createElement('div');
    head.className = 'pl-slot-head';
    const idxSpan = document.createElement('span');
    idxSpan.textContent = '#' + (k + 1);
    const effSel = document.createElement('select');
    fillEffectSelect(effSel);
    effSel.value = s.eff;
    const durInp = document.createElement('input');
    durInp.type = 'number';
    durInp.min = '0';
    durInp.max = '255';
    durInp.inputMode = 'numeric';
    durInp.value = s.dur;
    durInp.setAttribute('aria-label', 'Тривалість, с');
    const ovBtn = document.createElement('button');
    ovBtn.type = 'button';
    const delBtn = document.createElement('button');
    delBtn.type = 'button';
    delBtn.textContent = 'Видалити';
    head.append(idxSpan, effSel, durInp, ovBtn, delBtn);

    const ovBox = document.createElement('div');
    ovBox.className = 'pl-slot-ov';
    const open = plOvOpen.has(k);
    ovBox.hidden = !open;
    ovBtn.textContent = open ? 'Параметри ▴' : 'Параметри ▾';
    plFillSlotOv(ovBox, k);

    effSel.addEventListener('change', () => plSendSlot(k, { eff: effSel.value }));
    durInp.addEventListener('change', () => plSendSlot(k, { dur: durInp.value }));
    ovBtn.addEventListener('click', () => {
      const willOpen = ovBox.hidden;
      ovBox.hidden = !willOpen;
      ovBtn.textContent = willOpen ? 'Параметри ▴' : 'Параметри ▾';
      if (willOpen) plOvOpen.add(k); else plOvOpen.delete(k);
    });
    delBtn.addEventListener('click', () => plDeleteSlot(k));

    li.append(head, ovBox);
    list.appendChild(li);
  });
  $('plAddRow').hidden = plData.count >= 4;
}

async function plLoadPresets() {
  if (plPresets) return;
  try {
    const r = await api.get('/api/zones/playlist/presets');
    if (!Array.isArray(r.presets)) throw new Error('пошкоджена відповідь');
    plPresets = r.presets;
    $('plPresetBtn').disabled = false;
    $('plPresetError').textContent = '';
    $('plPreset').textContent = '';
    for (const p of plPresets) {
      const opt = document.createElement('option');
      opt.value = p.i;
      opt.textContent = p.name;
      $('plPreset').appendChild(opt);
    }
  } catch (e) {   // попробуем снова при следующем открытии редактора зоны
    $('plPresetBtn').disabled = true;
    $('plPresetError').textContent = 'Список пресетів не отримано від гірлянди.';
  }
}

function initPlaylist() {
  fillEffectSelect($('plAddEff'));
  setInterval(plPollActive, 2000);
  $('plMode').addEventListener('change', async () => {
    const mode = Number($('plMode').value);
    $('plRefRow').hidden = !(mode === 1 || mode === 4);
    const params = { i: zoneEditIdx, mode };
    if (mode === 1 || mode === 4) {
      const other = zonesData.zones.findIndex((z, i) => i !== zoneEditIdx);
      if (other < 0) { toast('Потрібна друга зона: цій нема за ким повторювати'); plRenderHead(); return; }
      params.ref = $('plRef').value === '' ? other : Number($('plRef').value);
    }
    try {
      await api.post('/api/zones/playlist/mode', params);
      await plReload();
    } catch (e) {
      toast(e.message);
      plRenderHead();
    }
  });
  $('plRef').addEventListener('change', async () => {
    if ($('plRef').value === '') return;
    try {
      await api.post('/api/zones/playlist/mode', { i: zoneEditIdx, mode: plData.mode, ref: Number($('plRef').value) });
      await plReload();
    } catch (e) {
      toast(e.message);
    }
  });
  $('plNext').addEventListener('click', async () => {
    try {
      await api.post('/api/zones/playlist/next', { i: zoneEditIdx });
      await plReload();
    } catch (e) {
      toast(e.message);
    }
  });
  $('plAddBtn').addEventListener('click', async () => {
    if (!plData || plData.count >= 4) return;
    try {
      await api.post('/api/zones/playlist/slot', { i: zoneEditIdx, k: plData.count, eff: $('plAddEff').value, dur: $('plAddDur').value });
      await plReload();
    } catch (e) {
      toast(e.message);
    }
  });
  $('plPresetBtn').addEventListener('click', async () => {
    if (!plPresets || !plPresets.length) return;
    if (!confirm('Замінити список ефектів цієї зони пресетом? Поточний список буде втрачено.')) return;
    try {
      await api.post('/api/zones/playlist/preset', { i: zoneEditIdx, preset: $('plPreset').value });
      plOvOpen.clear();
      await plReload();
      toast('Пресет застосовано', true);
    } catch (e) {
      toast(e.message);
    }
  });
  $('plCopyBtn').addEventListener('click', async () => {
    const to = $('plCopyTo').value;
    if (to === '') { toast('Вибери зону призначення'); return; }
    if (!confirm('Скопіювати плейлист цієї зони у вибрану? Її плейлист буде замінено.')) return;
    try {
      await api.post('/api/zones/playlist/copy', { from: zoneEditIdx, to });
      toast('Плейлист скопійовано', true);
    } catch (e) {
      toast(e.message);
    }
  });
}

async function deleteZone(idx) {
  const z = zonesData.zones[idx];
  if (!confirm('Видалити зону «' + z.name + '»?')) return;
  try {
    zonesData = await api.post('/api/zones/delete', { i: idx });
    if (zoneEditIdx === idx) closeZoneEditor();
    renderZoneList();
  } catch (e) {
    toast(e.message);
  }
}

function initZones() {
  EFFECT_NAMES.forEach((name, n) => {
    const opt = document.createElement('option');
    opt.value = n;
    opt.textContent = n + '. ' + name;
    $('zEff').appendChild(opt);
  });
  $('zEff').addEventListener('change', updateZoneScaleLabel);
  $('zMode').addEventListener('change', async () => {
    try {
      zonesData = await api.post('/api/zones/mode', { mode: $('zMode').checked ? 1 : 0 });
      renderZoneList();
    } catch (e) {
      toast(e.message);
      setVal('zMode', zonesData.mode === 1, true);
    }
  });
  $('zAdd').addEventListener('click', () => openZoneEditor(-1));
  $('zPreset').addEventListener('click', async () => {
    try {
      zonesData = await api.post('/api/zones/preset', { name: 'tree450' });
      renderZoneList();
      toast('Пресет «Ялинка 450» застосовано', true);
    } catch (e) {
      toast(e.code === 'ledAm' ? 'На вкладці «Стрічка» має бути рівно 450 світлодіодів' : e.message);
    }
  });
  $('zSave').addEventListener('click', saveZone);
  $('zCancel').addEventListener('click', closeZoneEditor);
  $('zDelete').addEventListener('click', () => { if (zoneEditIdx >= 0) deleteZone(zoneEditIdx); });
  $('zHighlight').addEventListener('click', async () => {
    try {
      if (zoneHlOn) {
        await api.post('/api/zones/highlight', { off: 1 });
        zoneHlOn = false;
        $('zHighlight').textContent = 'Підсвітити межі';
      } else {
        const f = zoneFields();
        // подсветить можно только уже сохранённую зону (нужен индекс на гирлянде)
        if (zoneEditIdx < 0) { toast('Спочатку збережи зону'); return; }
        await api.post('/api/zones/highlight', { i: zoneEditIdx });
        zoneHlOn = true;
        $('zHighlight').textContent = 'Вимкнути підсвічування';
      }
    } catch (e) {
      toast(e.message);
    }
  });
  $('zUseColor').addEventListener('change', updateZoneScaleLabel);
  for (const id of ['zBright', 'zSpeed', 'zScale', 'zR', 'zG', 'zB']) {
    const el = $(id);
    trackBusy(el);
    el.addEventListener('input', () => { $(id + '-val').textContent = el.value; });
  }
  document.addEventListener('gt-tab', (e) => { if (e.detail === 'zones') loadZones(); });
}

// ---------- вкладка «Участки»: физические участки ленты, проверка цветов, порядок RGB ----------
const ORDER_NAMES = ['RGB', 'RBG', 'GRB', 'GBR', 'BRG', 'BGR'];
const TEST_COLORS = [['ЧЕРВОНИЙ', '#ff0000'], ['ЗЕЛЕНИЙ', '#00ff00'], ['СИНІЙ', '#0000ff'], ['БІЛИЙ', '#ffffff'], ['НЕ СВІТИТЬСЯ', '#000000']];
const WIZ_FAIL = {
  3: 'Ділянка не світиться: перевір живлення, провід даних і номери світлодіодів.',
  4: 'Видно кілька кольорів: на ділянці є стрічки з різним порядком. Розділи її на дві ділянки й перевір кожну.',
  5: 'Світлодіоди ділянки показують різні кольори: розділи її по межі зміни кольору.',
  6: 'Результат не схожий ні на червоний, ні на зелений, ні на синій: порядок визначити не можна.',
  dup: 'Той самий колір названо двічі: відповіді суперечать одна одній.',
};

let segData = { count: 0, max: 12, segments: [] };
let segEditIdx = -1;
let ledTest = { mode: 0, targetType: 0, a: 0, b: 0, color: 3, brightPct: 10, stepMs: 1000, paused: 0 };
let wizard = { step: 0, channel: 0, start: 0, end: 0, proposedOrder: 0 };
let wizAnswers = [];
let ledTestTimer = 0;

// участки, пересекающие [start, end] (с нуля, включительно), кроме skip
const segOverlaps = (segments, start, end, skip) => segments.filter((s) => s.i !== skip && start <= s.end && s.start <= end);

// диапазоны из [0, total), не покрытые участками; участки отсортированы по start
function segGaps(segments, total) {
  const gaps = [];
  let pos = 0;
  for (const s of segments) {
    if (s.start >= total) break;
    if (s.start > pos) gaps.push([pos, s.start - 1]);
    pos = Math.max(pos, s.end + 1);
  }
  if (pos < total) gaps.push([pos, total - 1]);
  return gaps;
}

const rangeText = (start, end) => (start === end ? String(start + 1) : (start + 1) + '–' + (end + 1));
const globalOrderName = () => ORDER_NAMES[st ? st.order : 2] || '?';

// порядок RGB, настроенный для диапазона
function orderText(start, end) {
  const parts = segOverlaps(segData.segments, start, end, -1).map((s) => ORDER_NAMES[s.order] + ' («' + s.name + '»)');
  const outside = segGaps(segData.segments, end + 1).some(([, b]) => b >= start);
  if (outside) parts.push(globalOrderName() + (parts.length ? ' (поза ділянками)' : ' (спільний)'));
  return parts.join(', ');
}

async function setLedAmount(value) {
  const n = Number(value);
  try {
    if (Number.isInteger(n) && n >= 1 && st && n <= st.ledMax && n < st.ledAm) {
      const beyond = (await api.get('/api/segments/check', { ledAm: n })).beyond;
      if (beyond && !window.confirm('За новою межею (' + n + ') опиняться ділянки: ' + beyond + '. Вони не видаляються й не обрізаються, перевір їх на вкладці «Ділянки». Змінити кількість світлодіодів?')) {
        busy.clear();
        document.activeElement.blur();
        render(true);
        stripRender();
        return;
      }
    }
  } catch (e) { /* старая прошивка без участков: меняем без предупреждения */ }
  await setParams({ ledAm: value });
  stripRender();
}

function segRenderMap() {
  const box = $('segMap');
  box.textContent = '';
  const total = st ? st.ledAm : 0;
  if (!total) return;
  const add = (cls, len, color) => {
    const d = document.createElement('div');
    d.className = cls;
    d.style.flex = len + ' 0 0';
    if (color) d.style.background = color;
    box.appendChild(d);
  };
  let pos = 0;
  segData.segments.forEach((s, i) => {
    if (s.start >= total) return;
    if (s.start > pos) add('gap', s.start - pos);
    add('seg', Math.min(s.end, total - 1) - s.start + 1, ZONE_HUE(i));
    pos = s.end + 1;
  });
  if (pos < total) add('gap', total - pos);
}

function segRenderWarnings() {
  const warn = $('segWarn');
  const total = st ? st.ledAm : 0;
  const lines = [];
  if (total && !segData.segments.length) lines.push('Ділянок немає: вся стрічка використовує спільний порядок ' + globalOrderName() + '.');
  else if (total) {
    const gaps = segGaps(segData.segments, total);
    if (gaps.length) lines.push('Не входять у ділянки світлодіоди ' + gaps.map(([a, b]) => rangeText(a, b)).join(', ') + ': для них діє спільний порядок ' + globalOrderName() + '.');
  }
  for (const s of segData.segments) {
    if (total && s.end >= total) lines.push('Ділянка «' + s.name + '» (' + rangeText(s.start, s.end) + ') виходить за межу ' + total + ' світлодіодів.');
  }
  warn.textContent = lines.join(' ');
}

function segRenderList() {
  const list = $('segList');
  list.textContent = '';
  for (const s of segData.segments) {
    const li = document.createElement('li');
    const name = document.createElement('span');
    name.className = 'name';
    name.textContent = s.name + ' ';
    const range = document.createElement('span');
    range.className = 'range';
    range.textContent = 'світлодіоди ' + rangeText(s.start, s.end) + ', порядок ' + ORDER_NAMES[s.order];
    name.appendChild(range);
    const edit = document.createElement('button');
    edit.className = 'edit';
    edit.textContent = 'Змінити';
    edit.addEventListener('click', () => segOpenEditor(s.i));
    const del = document.createElement('button');
    del.className = 'del';
    del.textContent = 'Видалити';
    del.addEventListener('click', () => segRemove(s));
    li.append(name, edit, del);
    list.appendChild(li);
  }
  $('segAdd').disabled = segData.count >= segData.max;
}

function fillOptions(sel, options) {
  const old = sel.value;
  sel.textContent = '';
  for (const [value, text] of options) {
    const opt = document.createElement('option');
    opt.value = value;
    opt.textContent = text;
    sel.appendChild(opt);
  }
  if (options.some(([value]) => String(value) === old)) sel.value = old;
}

function segFillSelects() {
  const segs = segData.segments.map((s) => [s.i, s.name + ' (' + rangeText(s.start, s.end) + ')']);
  fillOptions($('ltTarget'), [['all', 'Уся стрічка'], ...segs.map(([i, t]) => ['seg' + i, t]), ['led', 'Один світлодіод']]);
  for (const id of ['bndSeg', 'bndSegB', 'wizSeg']) fillOptions($(id), segs);
  if (segs.length > 1 && $('bndSeg').value === $('bndSegB').value) $('bndSegB').value = segs[$('bndSeg').value === String(segs[0][0]) ? 1 : 0][0];
  $('ltLedRow').hidden = $('ltTarget').value !== 'led';
}

function stripRender() {
  if (st) {
    setVal('cfgLedAm', st.ledAm);
    $('cfgLedAm').max = st.ledMax;
  }
  segRenderMap();
  segRenderWarnings();
  ledTestRenderStatus();
}

function segApply(data) {
  segData = data;
  segRenderList();
  segFillSelects();
  stripRender();
}

async function segLoad() {
  try {
    segApply(await api.get('/api/segments'));
  } catch (e) {
    toast(e.message);
  }
}

function segOpenEditor(idx) {
  segEditIdx = idx;
  const s = idx >= 0 ? segData.segments[idx] : null;
  const free = segGaps(segData.segments, st ? st.ledAm : 0)[0];
  $('segEditorTitle').textContent = s ? 'Ділянка: ' + s.name : 'Нова ділянка';
  $('segName').value = s ? s.name : '';
  $('segStart').value = s ? s.start + 1 : free ? free[0] + 1 : '';
  $('segEnd').value = s ? s.end + 1 : free ? free[1] + 1 : '';
  $('segOrder').value = s ? s.order : st ? st.order : 2;
  $('segHint').textContent = '';
  $('segEditor').hidden = false;
  $('segEditor').scrollIntoView({ behavior: 'smooth', block: 'nearest' });
}

function segCloseEditor() {
  segEditIdx = -1;
  $('segEditor').hidden = true;
}

// проверка до отправки: прошивка на пересечение отвечает только кодом «range»
function segValidate(name, start, end) {
  if (!name) return 'Введи назву ділянки';
  const max = st ? st.ledMax : 1000;
  if (!Number.isInteger(start) || !Number.isInteger(end) || start < 0 || end < 0 || start >= max || end >= max) return 'Номери світлодіодів: цілі числа від 1 до ' + max;
  if (start > end) return 'Перший світлодіод має бути не більшим за останній';
  const cross = segOverlaps(segData.segments, start, end, segEditIdx)[0];
  if (cross) return 'Перетинається з ділянкою «' + cross.name + '» (' + rangeText(cross.start, cross.end) + ')';
  if (segEditIdx < 0 && segData.count >= segData.max) return 'Вільних місць немає: не більше ' + segData.max + ' ділянок';
  return '';
}

async function segSaveEditor() {
  const name = $('segName').value.trim();
  const start = Number($('segStart').value) - 1;
  const end = Number($('segEnd').value) - 1;
  const bad = segValidate(name, start, end);
  if (bad) { $('segHint').textContent = bad; return; }
  const params = { name, start, end, order: $('segOrder').value };
  if (segEditIdx >= 0) params.i = segEditIdx;
  try {
    segApply(await api.post('/api/segments', params));
    segCloseEditor();
    toast('Ділянку збережено', true);
  } catch (e) {
    $('segHint').textContent = e.message;
  }
}

async function segRemove(s) {
  if (!window.confirm('Видалити ділянку «' + s.name + '»? Її світлодіоди перейдуть на спільний порядок ' + globalOrderName() + '.')) return;
  try {
    segApply(await api.post('/api/segments/delete', { i: s.i }));
    segCloseEditor();
  } catch (e) {
    toast(e.message);
  }
}

// диапазон, который сейчас проверяется, [start, end] с нуля
function ledTestRange(t) {
  const total = st ? st.ledAm : 0;
  if (t.targetType === 1) {
    const s = segData.segments[t.a];
    return s ? [s.start, Math.min(s.end, total - 1)] : null;
  }
  if (t.targetType === 2) return [t.a, t.a];
  if (t.targetType === 3) return [t.a, t.b - 1];
  return total ? [0, total - 1] : null;
}

function ledTestRenderStatus() {
  const t = ledTest;
  const running = t.mode !== 0;
  const wiz = wizard.step !== 0;
  let name = 'ТЕСТ НЕ ЙДЕ';
  let swatch = '';
  let detail = '';
  if (wizard.step === 1) {
    name = 'КАНАЛ ' + (wizard.channel + 1) + ' З 3';
    detail = 'Триває визначення порядку: колір називаєш ти. Світлодіоди ' + rangeText(wizard.start, wizard.end) + '.';
  } else if (running) {
    const color = t.mode === 3 ? TEST_COLORS[3] : TEST_COLORS[t.color];
    name = color[0];
    swatch = color[1];
    if (t.mode === 3) {
      const a = segData.segments[t.a];
      const b = segData.segments[t.b];
      detail = 'По черзі білим: «' + (a ? a.name + '» (' + rangeText(a.start, a.end) + ')' : '?»') + ' і «' + (b ? b.name + '» (' + rangeText(b.start, b.end) + ')' : '?»') + ', крок ' + t.stepMs / 1000 + ' с.';
    } else {
      const r = ledTestRange(t);
      detail = (t.color === 4 ? 'Очікується: нічого не горить. ' : 'Зараз має світитися ' + name + ' колір. ') +
        (r ? (r[0] === r[1] ? 'Світлодіод ' : 'Світлодіоди ') + rangeText(r[0], r[1]) + '. Порядок: ' + orderText(r[0], r[1]) + '.' : 'Ділянки більше немає.') +
        ' Колір ' + (t.color + 1) + ' з ' + TEST_COLORS.length + (t.mode === 2 ? ', автоматично кожні ' + t.stepMs / 1000 + ' с' : ', вручну') + (t.paused ? ', пауза' : '') + '.';
    }
  }
  $('ltColorName').textContent = name;
  $('ltSwatch').style.background = swatch;
  $('ltSwatch').hidden = !swatch;
  $('ltInfo').textContent = detail;
  $('ltPower').hidden = !(st && !st.power);
  $('ltPrev').disabled = $('ltNext').disabled = !running || wiz || t.mode === 3;
  $('ltPause').disabled = !(t.mode >= 2 && !t.paused) || wiz;
  $('ltResume').disabled = !(running && t.paused) || wiz;
  $('ltStop').disabled = !running || wiz;
  for (const el of document.querySelectorAll('#ltColors button, #ltAuto, #ltTarget, #ltLed, #bndCard button, #bndCard input, #bndCard select')) el.disabled = wiz;
  const few = segData.segments.length < 2;
  if (!segData.segments.length) for (const id of ['bndFirst', 'bndLast', 'bndWhole']) $(id).disabled = true;
  if (few) $('bndAlt').disabled = true;
  setVal('ltBright', t.brightPct);
  $('ltBright-val').textContent = $('ltBright').value + '%';
  $('bndLedNow').textContent = running && t.targetType === 2 && t.mode !== 3 ? 'Зараз має світитися світлодіод ' + (t.a + 1) + '.' : '';
  if (running && t.targetType === 2 && !busy.has('bndLed') && document.activeElement !== $('bndLed')) $('bndLed').value = t.a + 1;
  $('testBanner').hidden = !(running || wiz);
  $('testBannerText').textContent = wiz ? 'Триває визначення порядку кольорів, ефекти зупинені.' : 'Триває перевірка стрічки' + (t.paused ? ' (пауза)' : '') + ', ефекти зупинені.';
  wizRender();
}

function wizRender() {
  const step = wizard.step;
  $('wizIdle').hidden = step !== 0;
  $('wizChannel').hidden = step !== 1;
  $('wizConfirm').hidden = step !== 2;
  $('wizStart').disabled = !segData.segments.length;
  if (step === 1) $('wizQuestion').textContent = 'Канал ' + (wizard.channel + 1) + ' з 3. Яким кольором світяться світлодіоди ' + rangeText(wizard.start, wizard.end) + '?';
  if (step === 2) {
    const lit = ledTest.mode !== 0;
    $('wizCheck').textContent = lit
      ? 'Знайдено порядок ' + ORDER_NAMES[wizard.proposedOrder] + '. Світлодіоди ' + rangeText(wizard.start, wizard.end) + ' зараз мають бути ЧЕРВОНИМИ. Вони червоні?'
      : 'Контрольний червоний згас за тайм-аутом. Скасуй і повтори визначення.';
    $('wizYes').disabled = !lit;
  }
}

async function ledTestLoad() {
  try {
    const [test, wiz] = await Promise.all([api.get('/api/ledtest'), api.get('/api/wizard')]);
    ledTest = test;
    wizard = wiz;
    $('ltStatus').textContent = '';
    ledTestRenderStatus();
  } catch (e) {
    $('ltStatus').textContent = 'Контролер не відповідає: стан міг змінитися.';
  }
  ledTestSchedule();
}

// тест идёт на контроллере сам: страница только читает его состояние
function ledTestSchedule() {
  clearTimeout(ledTestTimer);
  if (!ledTest.mode && !wizard.step) return;
  ledTestTimer = setTimeout(ledTestLoad, $('tab-strip').classList.contains('active') ? 500 : 3000);
}

async function ledTestSend(path, params) {
  try {
    ledTest = await api.post('/api/ledtest/' + path, params);
    $('ltStatus').textContent = 'Контролер прийняв команду.';
    ledTestRenderStatus();
    ledTestSchedule();
    return true;
  } catch (e) {
    $('ltStatus').textContent = 'Команду не виконано: ' + e.message;
    toast(e.message);
    return false;
  }
}

function ledNumber(id) {
  const n = Number($(id).value);
  if (Number.isInteger(n) && n >= 1 && st && n <= st.ledAm) return n - 1;
  toast('Номер світлодіода: від 1 до ' + (st ? st.ledAm : '?'));
  return -1;
}

function ledTestStartColor(color) {
  const target = $('ltTarget').value;
  if (target === 'all') return ledTestSend('start', { target: 0, color });
  if (target !== 'led') return ledTestSend('start', { target: 1, a: target.slice(3), color });
  const a = ledNumber('ltLed');
  return a < 0 ? Promise.resolve(false) : ledTestSend('start', { target: 2, a, color });
}

async function ledTestAutoStart() {
  const step = Math.round(Number($('ltStep').value.replace(',', '.')) * 1000);
  if (!(step >= 100 && step <= 60000)) { toast('Крок: від 0,1 до 60 секунд'); return; }
  if (await ledTestStartColor(0)) await ledTestSend('auto', { step });
}

async function boundaryMove(delta) {
  if (ledTest.mode && ledTest.targetType === 2) return ledTestSend('boundary', { action: delta > 0 ? 'next' : 'prev' });
  const led = ledNumber('bndLed');
  if (led >= 0) await ledTestSend('boundary', { action: 'manual', led: Math.max(0, Math.min(st.ledAm - 1, led + delta)) });
}

async function wizSend(path, params) {
  try {
    const r = await api.post('/api/wizard/' + path, params);
    await ledTestLoad();
    return r;
  } catch (e) {
    toast(e.message);
    return null;
  }
}

async function wizBegin() {
  const s = segData.segments[Number($('wizSeg').value)];
  if (!s) return;
  if (ledTest.mode && !(await ledTestSend('stop'))) return;
  wizAnswers = [];
  $('wizResult').textContent = '';
  await wizSend('start', { start: s.start, end: s.end, name: s.name });
}

async function wizReply(ans) {
  const duplicate = ans < 3 && wizAnswers.includes(ans);
  const r = await wizSend('answer', { ans });
  if (!r) return;
  wizAnswers.push(ans);
  if (r.step === 0) $('wizResult').textContent = (duplicate ? WIZ_FAIL.dup : WIZ_FAIL[ans] || WIZ_FAIL[6]) + ' Нічого не збережено.';
}

// участок уже есть: прошивка не умеет переписать его через confirm, поэтому тест закрывается, а порядок сохраняется правкой участка
async function wizAccept() {
  const { start, end, proposedOrder } = wizard;
  const s = segData.segments.find((x) => x.start === start && x.end === end);
  const r = await wizSend('confirm', { ok: s ? 0 : 1 });
  if (!r) return;
  try {
    if (s) segApply(await api.post('/api/segments', { i: s.i, order: proposedOrder }));
    else if (!r.saved) throw new Error('ділянку не створено: діапазон зайнятий або місць немає');
    else await segLoad();
    $('wizResult').textContent = 'Збережено порядок ' + ORDER_NAMES[proposedOrder] + (s ? ' для ділянки «' + s.name + '».' : '.');
  } catch (e) {
    $('wizResult').textContent = 'Не збережено: ' + e.message;
  }
}

async function wizDrop(message) {
  if (await wizSend('cancel')) $('wizResult').textContent = message;
}

function stripStart() {
  api.get('/api/segments').then((data) => { segApply(data); ledTestLoad(); }).catch(() => { /* старая прошивка или нет связи */ });
}

// названия зон и участков прошивка хранит в 15 байтах UTF-8: лишнее отсекается уже в поле ввода
function limitName(input) {
  input.addEventListener('input', () => {
    const fit = fitBytes(input.value, 15);
    if (fit !== input.value) input.value = fit;
  });
}

function initStrip() {
  limitName($('segName'));
  limitName($('zName'));
  $('cfgLedAm').addEventListener('change', () => { if ($('cfgLedAm').value !== '') setLedAmount($('cfgLedAm').value); });
  $('segAdd').addEventListener('click', () => segOpenEditor(-1));
  $('segSave').addEventListener('click', segSaveEditor);
  $('segCancel').addEventListener('click', segCloseEditor);
  TEST_COLORS.forEach((_, color) => $('ltColor' + color).addEventListener('click', () => ledTestStartColor(color)));
  $('ltTarget').addEventListener('change', () => {
    $('ltLedRow').hidden = $('ltTarget').value !== 'led';
    if (ledTest.mode === 1) ledTestStartColor(ledTest.color);
  });
  $('ltLed').addEventListener('change', () => { if (ledTest.mode === 1) ledTestStartColor(ledTest.color); });
  $('ltPrev').addEventListener('click', () => ledTestSend('prev'));
  $('ltNext').addEventListener('click', () => ledTestSend('next'));
  $('ltAuto').addEventListener('click', ledTestAutoStart);
  $('ltPause').addEventListener('click', () => ledTestSend('pause'));
  $('ltResume').addEventListener('click', () => ledTestSend('resume'));
  $('ltStop').addEventListener('click', () => ledTestSend('stop'));
  trackBusy($('ltBright'));
  const sendBright = debounced((pct) => ledTestSend('bright', { pct }), 150);
  $('ltBright').addEventListener('input', () => {
    $('ltBright-val').textContent = $('ltBright').value + '%';
    sendBright($('ltBright').value);
  });
  for (const [id, action] of [['bndFirst', 'first'], ['bndLast', 'last'], ['bndWhole', 'whole']]) {
    $(id).addEventListener('click', () => ledTestSend('boundary', { action, seg: $('bndSeg').value }));
  }
  $('bndAlt').addEventListener('click', () => {
    if ($('bndSeg').value === $('bndSegB').value) { toast('Вибери дві різні ділянки'); return; }
    ledTestSend('alt', { segA: $('bndSeg').value, segB: $('bndSegB').value });
  });
  $('bndPrev').addEventListener('click', () => boundaryMove(-1));
  $('bndNext').addEventListener('click', () => boundaryMove(1));
  $('bndLed').addEventListener('change', () => {
    const led = ledNumber('bndLed');
    if (led >= 0) ledTestSend('boundary', { action: 'manual', led });
  });
  $('wizStart').addEventListener('click', wizBegin);
  for (const b of document.querySelectorAll('#wizAnswers button')) b.addEventListener('click', () => wizReply(Number(b.dataset.ans)));
  $('wizCancel').addEventListener('click', () => wizDrop('Скасовано, нічого не збережено.'));
  $('wizYes').addEventListener('click', wizAccept);
  $('wizNo').addEventListener('click', () => wizDrop('Порядок не збережено. Повтори визначення.'));
  $('testBannerStop').addEventListener('click', () => (wizard.step ? wizDrop('Скасовано, нічого не збережено.') : ledTestSend('stop')));
  document.addEventListener('gt-tab', (e) => { if (e.detail === 'strip') { segLoad(); ledTestLoad(); } });
}

// ---------- геометрия карты координат (чистые функции, проверяются в web/test) ----------
function hexToPoints(hex) {
  const pts = [];
  for (let i = 0; i + 3 < hex.length; i += 4) {
    pts.push({ x: parseInt(hex.substr(i, 2), 16), y: parseInt(hex.substr(i + 2, 2), 16) });
  }
  return pts;
}

function pointsToHex(pts) {
  let s = '';
  for (const p of pts) s += (p.x < 16 ? '0' : '') + p.x.toString(16) + (p.y < 16 ? '0' : '') + p.y.toString(16);
  return s;
}

const clamp255 = (v) => Math.max(0, Math.min(255, Math.round(v)));

// масштаб и сдвиг, при которых вся карта помещается в w x h с отступом pad; пропорции сохраняются
function fitView(pts, w, h, pad) {
  let minX = 255, maxX = 0, minY = 255, maxY = 0;
  for (const p of pts) {
    minX = Math.min(minX, p.x); maxX = Math.max(maxX, p.x);
    minY = Math.min(minY, p.y); maxY = Math.max(maxY, p.y);
  }
  if (!pts.length) { minX = minY = 0; maxX = maxY = 1; }
  const rx = Math.max(maxX - minX, 1);
  const ry = Math.max(maxY - minY, 1);
  const s = Math.max(0.01, Math.min((w - 2 * pad) / rx, (h - 2 * pad) / ry));
  return { s, ox: (w - rx * s) / 2 - minX * s, oy: (h - ry * s) / 2 - minY * s };
}

// Масштаб карты. base - вид, вписывающий всю карту (fitView), zoom - во сколько раз ближе, pan - сдвиг в пикселях;
// увеличение идёт вокруг центра холста (w x h). Чистые функции: проверяются в web/test.
const ZOOM_MIN = 1;
const ZOOM_MAX = 20;

function zoomedView(base, zoom, pan, w, h) {
  const cx = w / 2;
  const cy = h / 2;
  return { s: base.s * zoom, ox: (base.ox - cx) * zoom + cx + pan.x, oy: (base.oy - cy) * zoom + cy + pan.y };
}

// сдвиг не уводит карту за пределы кадра дальше, чем на её размер при данном масштабе
function clampPan(zoom, pan, w, h) {
  const lx = (w * zoom) / 2;
  const ly = (h * zoom) / 2;
  return { x: Math.max(-lx, Math.min(lx, pan.x)), y: Math.max(-ly, Math.min(ly, pan.y)) };
}

// новое {zoom, pan} после увеличения в factor раз вокруг точки p экрана: точка карты под p остаётся на месте.
// Масштаб 1 - вся карта по центру (сдвиг сбрасывается).
function zoomAround(zoom, pan, factor, p, w, h) {
  const nz = Math.max(ZOOM_MIN, Math.min(ZOOM_MAX, zoom * factor));
  if (nz <= ZOOM_MIN + 1e-9) return { zoom: ZOOM_MIN, pan: { x: 0, y: 0 } };
  const k = nz / zoom;
  const cx = w / 2;
  const cy = h / 2;
  return { zoom: nz, pan: clampPan(nz, { x: p.x - cx - (p.x - cx - pan.x) * k, y: p.y - cy - (p.y - cy - pan.y) * k }, w, h) };
}

const toScreen = (p, v) => ({ x: v.ox + p.x * v.s, y: v.oy + p.y * v.s });
const toWorld = (sx, sy, v) => ({ x: clamp255((sx - v.ox) / v.s), y: clamp255((sy - v.oy) / v.s) });

// ближайшая к экранной точке карта-точка в пределах maxDist пикселей; при равенстве - с меньшим номером
function nearestPoint(pts, sx, sy, v, maxDist) {
  let best = -1;
  let bestD = maxDist * maxDist;
  for (let i = 0; i < pts.length; i++) {
    const q = toScreen(pts[i], v);
    const d = (q.x - sx) * (q.x - sx) + (q.y - sy) * (q.y - sy);
    if (d < bestD) { bestD = d; best = i; }
  }
  return best;
}

// подозрительные точки: далеко от обоих соседей по ленте (для крайних - от единственного соседа).
// Порог - k медианных шагов; один длинный шаг между секциями гирлянды точку подозрительной не делает.
function suspiciousPoints(pts, k) {
  const n = pts.length;
  if (n < 4) return [];
  const steps = [];
  for (let i = 0; i + 1 < n; i++) steps.push(Math.hypot(pts[i + 1].x - pts[i].x, pts[i + 1].y - pts[i].y));
  const sorted = steps.slice().sort((a, b) => a - b);
  const med = sorted[Math.floor(sorted.length / 2)];
  if (!(med > 0)) return [];
  const lim = (k || 4) * med;
  const out = [];
  for (let i = 0; i < n; i++) {
    const prev = i > 0 ? steps[i - 1] : null;
    const next = i < n - 1 ? steps[i] : null;
    const bad = (prev === null || prev > lim) && (next === null || next > lim);
    if (bad) out.push(i);
  }
  return out;
}

// ---------- вкладка «Координаты» ----------
const coords = { zoom: 1, pan: { x: 0, y: 0 }, base: null, baseFrozen: null, pointers: new Map(), pinch: null, panning: null, pts: [], orig: [], sel: 0, dirty: false, drag: false, lit: false, view: null, sus: [], est: new Set(), under: [], underOnBoard: false };   // under - контур схемы «соты» (подложка, не записывается); underOnBoard - карта с этим контуром уже сохранена на гирлянде

// контур относится к конкретной карте: любая другая схема (спираль, калибровка, сцена) его убирает
function coordsClearUnder() {
  coords.under = [];
  coords.underOnBoard = false;
}

function coordsSetDirty(d) {
  coords.dirty = d;
  $('cSave').disabled = !d;
  $('cUndo').disabled = !d;
}

function coordsLedLight() {
  if (!coords.pts.length) return;
  coords.lit = true;
  api.post('/api/led', { i: coords.sel }).catch((e) => toast(e.message));
}
const coordsLedLightSoon = debounced(coordsLedLight, 120);

function coordsLedOff() {
  if (!coords.lit) return;
  coords.lit = false;
  api.post('/api/led', { off: 1 }).catch(() => {});
}

function coordsDraw() {
  const cv = $('cCanvas');
  const dpr = window.devicePixelRatio || 1;
  const w = cv.clientWidth;
  const h = cv.clientHeight;
  if (!w || !h) return;
  if (cv.width !== Math.round(w * dpr) || cv.height !== Math.round(h * dpr)) {
    cv.width = Math.round(w * dpr);
    cv.height = Math.round(h * dpr);
  }
  const g = cv.getContext('2d');
  g.setTransform(dpr, 0, 0, dpr, 0, 0);
  g.clearRect(0, 0, w, h);
  const pts = coords.pts;
  if (!pts.length) return;
  const cs = getComputedStyle(document.documentElement);
  const accent = cs.getPropertyValue('--accent').trim() || '#ffb020';
  const line = cs.getPropertyValue('--muted').trim() || '#888';
  const text = cs.getPropertyValue('--text').trim() || '#000';
  const under = coords.under.length && $('hxOutline').checked ? coords.under : [];
  // вид подгоняется и под контур схемы, если он показан (светодиоды лежат внутри него и от краёв отступают)
  const viewPts = under.length ? pts.concat(under.flatMap((e) => [{ x: e[0], y: e[1] }, { x: e[2], y: e[3] }])) : pts;
  // вид: вписывающий всю карту, затем масштаб и сдвиг; пока тянут точку, вписывающий вид не меняется (карта не уезжает из-под пальца)
  coords.base = coords.baseFrozen || fitView(viewPts, w, h, 28);
  coords.view = zoomedView(coords.base, coords.zoom, coords.pan, w, h);
  const v = coords.view;
  if (under.length) {
    g.strokeStyle = text;
    g.globalAlpha = 0.28;
    g.lineWidth = 1.5;
    g.beginPath();
    for (const e of under) {
      const a = toScreen({ x: e[0], y: e[1] }, v);
      const b = toScreen({ x: e[2], y: e[3] }, v);
      g.moveTo(a.x, a.y);
      g.lineTo(b.x, b.y);
    }
    g.stroke();
    g.globalAlpha = 1;
  }
  if ($('cLine').checked) {
    g.strokeStyle = line;
    g.globalAlpha = 0.45;
    g.lineWidth = 1;
    g.beginPath();
    pts.forEach((p, i) => { const q = toScreen(p, v); if (i) g.lineTo(q.x, q.y); else g.moveTo(q.x, q.y); });
    g.stroke();
    g.globalAlpha = 1;
  }
  const r = (pts.length > 300 ? 2.5 : 4) * Math.min(2.5, 1 + (coords.zoom - 1) * 0.3);   // при увеличении точки крупнее
  pts.forEach((p, i) => {
    const q = toScreen(p, v);
    g.fillStyle = 'hsl(' + Math.round((i / pts.length) * 300) + ',80%,55%)';
    g.beginPath();
    g.arc(q.x, q.y, r, 0, 7);
    g.fill();
  });
  g.lineWidth = 2;
  g.strokeStyle = '#ff9f1a';   // оценённые по соседям (светодиод не нашли на видео): пунктирное кольцо
  g.setLineDash([3, 3]);
  for (const i of coords.est) {
    if (!pts[i]) continue;
    const q = toScreen(pts[i], v);
    g.beginPath();
    g.arc(q.x, q.y, r + 5, 0, 7);
    g.stroke();
  }
  g.setLineDash([]);
  g.strokeStyle = '#ff4d4d';
  for (const i of coords.sus) {
    const q = toScreen(pts[i], v);
    g.beginPath();
    g.arc(q.x, q.y, r + 5, 0, 7);
    g.stroke();
  }
  const sp = pts[coords.sel];
  if (sp) {
    const q = toScreen(sp, v);
    g.strokeStyle = accent;
    g.lineWidth = 3;
    g.beginPath();
    g.arc(q.x, q.y, r + 6, 0, 7);
    g.stroke();
    g.fillStyle = text;
    g.font = '12px system-ui, sans-serif';
    g.fillText(String(coords.sel + 1), q.x + r + 8, q.y - r - 6);
  }
}

function coordsRefreshInfo() {
  coords.sus = suspiciousPoints(coords.pts, 4);
  const n = coords.pts.length;
  const empty = n > 0 && coords.pts.every((p) => p.x === coords.pts[0].x && p.y === coords.pts[0].y);
  $('cEmpty').hidden = !empty;
  $('cInfo').textContent = 'Світлодіодів: ' + n + ', підозрілих: ' + coords.sus.length +
    (coords.est.size ? ', оцінено за сусідами: ' + coords.est.size : '') + (coords.dirty ? ' · є незбережені зміни' : '');
}

function coordsSync() {
  const p = coords.pts[coords.sel];
  if (p) {
    if (document.activeElement !== $('cX')) $('cX').value = p.x;
    if (document.activeElement !== $('cY')) $('cY').value = p.y;
    if (document.activeElement !== $('cIdx')) $('cIdx').value = coords.sel + 1;
  }
  $('cIdx').max = Math.max(1, coords.pts.length);
  coordsRefreshInfo();
  coordsDraw();
}

function coordsSelect(i) {
  const n = coords.pts.length;
  if (!n) return;
  coords.sel = ((i % n) + n) % n;
  coordsReveal();
  coordsSync();
  coordsLedLightSoon();
}

// при увеличении выбранный светодиод не должен оказаться за краем кадра: карта сдвигается так, чтобы он был виден
function coordsReveal() {
  const cv = $('cCanvas');
  const p = coords.pts[coords.sel];
  if (!p || !coords.view || coords.zoom <= ZOOM_MIN) return;
  const w = cv.clientWidth;
  const h = cv.clientHeight;
  const q = toScreen(p, coords.view);
  const m = 30;
  if (q.x >= m && q.x <= w - m && q.y >= m && q.y <= h - m) return;
  coords.pan = clampPan(coords.zoom, { x: coords.pan.x + w / 2 - q.x, y: coords.pan.y + h / 2 - q.y }, w, h);
}

// масштаб вокруг точки экрана (по умолчанию центра холста) в factor раз
function coordsZoom(factor, at) {
  const cv = $('cCanvas');
  const w = cv.clientWidth;
  const h = cv.clientHeight;
  const r = zoomAround(coords.zoom, coords.pan, factor, at || { x: w / 2, y: h / 2 }, w, h);
  coords.zoom = r.zoom;
  coords.pan = r.pan;
  coordsZoomLabel();
  coordsDraw();
}

// вписать карту целиком (после построения новой схемы, по кнопке)
function coordsZoomFit() {
  coords.zoom = ZOOM_MIN;
  coords.pan = { x: 0, y: 0 };
  coordsZoomLabel();
  coordsDraw();
}

function coordsZoomLabel() {
  const el = $('cZoomVal');
  if (el) el.textContent = '×' + (Math.round(coords.zoom * 10) / 10);
}

async function coordsLoad() {
  try {
    const d = await api.get('/api/xy');
    coords.pts = hexToPoints(d.xy);
    coords.orig = coords.pts.map((p) => ({ x: p.x, y: p.y }));
    coords.sel = Math.min(coords.sel, Math.max(0, coords.pts.length - 1));
    coords.est = new Set();
    coordsSetDirty(false);
    coordsSync();
  } catch (e) {
    toast(e.message);
  }
}

async function coordsSave() {
  try {
    const r = await api.post('/api/xy', { n: coords.pts.length }, pointsToHex(coords.pts));
    coords.orig = coords.pts.map((p) => ({ x: p.x, y: p.y }));
    if (coords.under.length) coords.underOnBoard = true;
    coordsSetDirty(false);
    coordsRefreshInfo();
    toast('Збережено: розмір карти ' + r.w + ' × ' + r.h, true);
  } catch (e) {
    toast(e.message);
    if (e.code === 'count') coordsLoad();
  }
}

function coordsEdit(i, x, y) {
  coords.est.delete(i);   // поправленная вручную точка больше не «оценка»
  coords.pts[i] = { x: clamp255(x), y: clamp255(y) };
  coordsSetDirty(true);
  coordsSync();
}

// результат калибровки по видео: точки попадают в редактор как несохранённая правка
async function coordsApplyResult(pts, est) {
  await coordsLoad();   // orig - то, что сейчас на гирлянде
  if (pts.length !== coords.orig.length) throw new Error('Кількість світлодіодів змінилася, повтори калібрування');
  coordsClearUnder();   // другая схема: контур «сот» больше не подходит
  coordsZoomFit();
  coords.pts = pts.map((p) => ({ x: p.x, y: p.y }));
  coords.est = new Set(est);
  coords.sel = 0;
  coordsSetDirty(true);
  coordsSync();
}

// ---------- схема «спираль» (цилиндр, конус) ----------
// Лента намотана рядами снизу вверх: counts - светодиодов в рядах N1, N2, ... (нижний первый), остаток до total образует
// последний (верхний) ряд. Ряды идут слева направо, каждый центрируется; шаг между светодиодами одинаковый во всех рядах
// (у конуса верхние ряды уже), gap - расстояние между рядами в шагах светодиода (в интерфейсе по умолчанию 3: так точки
// разных рядов не сливаются и их удобно править вручную). Ось Y направлена вниз, как в кадре камеры:
// нижний ряд получает наибольший Y (так считает эффект «огонь»). Возвращает {pts, rows} или {error}.
function spiralLayout(counts, total, gap) {
  if (!Number.isInteger(total) || total < 1) return { error: 'Немає світлодіодів' };
  if (!Number.isFinite(gap) || gap < 0.2 || gap > 10) return { error: 'Відстань між рядами: від 0,2 до 10 кроків' };
  let used = 0;
  for (let i = 0; i < counts.length; i++) {
    const n = counts[i];
    if (!Number.isInteger(n) || n < 1) return { error: 'N' + (i + 1) + ': ціле число від 1' };
    used += n;
  }
  if (used > total) return { error: 'Сума рядів (' + used + ') більша за кількість світлодіодів S (' + total + ')' };
  const rows = counts.slice();
  if (used < total || rows.length === 0) rows.push(total - used);   // остаток - верхний ряд
  const widthU = Math.max(...rows.map((n) => n - 1));   // ширина самого длинного ряда в шагах светодиода
  const heightU = (rows.length - 1) * gap;
  const AREA = 240;                                      // поле 0..255 с отступом около 7 по краям
  let s = Infinity;
  if (widthU > 0) s = Math.min(s, AREA / widthU);
  if (heightU > 0) s = Math.min(s, AREA / heightU);
  if (!Number.isFinite(s)) s = 0;                        // единственный светодиод
  const pts = [];
  rows.forEach((n, r) => {
    const yu = (rows.length - 1 - r) * gap;              // верхний ряд - 0, нижний - самый большой Y
    for (let i = 0; i < n; i++) {
      pts.push({
        x: clamp255(Math.round(127.5 + (i - (n - 1) / 2) * s)),
        y: clamp255(Math.round(127.5 + (yu - heightU / 2) * s)),
      });
    }
  });
  return { pts, rows };
}

// Карта, перевёрнутая по вертикали: Y зеркалится внутри занятой высоты (min + max − y), X не меняется.
// Нужна, если на ленте физически первый светодиод внизу, а схема построена наоборот (или камера видела ленту вверх ногами).
function flipVertical(pts) {
  if (!pts.length) return [];
  let lo = 255, hi = 0;
  for (const p of pts) {
    if (p.y < lo) lo = p.y;
    if (p.y > hi) hi = p.y;
  }
  return pts.map((p) => ({ x: p.x, y: clamp255(lo + hi - p.y) }));
}

const SPIRAL_KEY = 'gt-spiral-v2';   // v2: расстояние между рядами по умолчанию 3; значение из прежней версии (1) не восстанавливается
const spiral = { counts: [''] };   // значения полей N1, N2... как введены (строки)

function spiralRead() {
  const counts = spiral.counts.map((v) => (v === '' ? NaN : Number(v)));
  return { counts, gap: Number($('spGap').value.replace(',', '.')) };
}

function spiralRender() {
  const box = $('spRows');
  box.textContent = '';
  spiral.counts.forEach((v, i) => {
    const lab = document.createElement('label');
    lab.append('N' + (i + 1));
    const inp = document.createElement('input');
    inp.type = 'number';
    inp.min = '1';
    inp.inputMode = 'numeric';
    inp.value = v;
    inp.id = 'spN' + (i + 1);
    inp.addEventListener('input', () => { spiral.counts[i] = inp.value; spiralInfo(); });
    lab.append(inp);
    box.append(lab);
  });
  $('spDel').disabled = spiral.counts.length <= 1;
  spiralInfo();
}

// пояснение под полями: сколько светодиодов в последнем ряду и можно ли строить
function spiralInfo() {
  const total = st ? st.ledAm : coords.orig.length;   // актуальное число светодиодов (опрос раз в 2 с), а не загруженной ранее карты
  const { counts, gap } = spiralRead();
  const r = spiralLayout(counts, total, gap);
  const sum = counts.reduce((a, b) => a + (Number.isFinite(b) ? b : 0), 0);
  $('spBuild').disabled = !!r.error;
  if (!total) {
    $('spInfo').textContent = 'Кількість світлодіодів ще не отримано з гірлянди.';
  } else if (r.error) {
    $('spInfo').textContent = 'S = ' + total + ', у вказаних рядах: ' + sum + '. ' + r.error + '.';
  } else {
    const last = r.rows[r.rows.length - 1];
    $('spInfo').textContent = 'S = ' + total + '. Рядів: ' + r.rows.length + ' (' + r.rows.join(' + ') + '), останній ряд — залишок: ' + last + '.';
  }
}

// ---------- схема «соты» (файл экспорта из Hex Router Designer) ----------
const hex = { map: null, layout: null, error: '' };

// пояснение под выбором файла и состояние кнопки
function hexInfo() {
  const info = $('hxInfo');
  const build = $('hxBuild');
  build.disabled = true;
  if (hex.error) { info.textContent = hex.error; return; }
  if (!hex.map) { info.textContent = 'Файл не вибрано.'; return; }
  const m = hex.map;
  let text = (m.name ? '«' + m.name + '»: ' : '') + m.count + ' світлодіодів, габарити ' + m.widthMm + ' × ' + m.heightMm + ' мм, ребер контуру: ' + m.outline.length + '.';
  for (const w of hex.layout.warnings) text += ' ' + w;
  if (!st) {
    text += ' Зв’язок із гірляндою ще не встановлено.';
  } else if (m.count > st.ledMax) {
    text += ' УВАГА: схемі потрібно ' + m.count + ' світлодіодів, а прошивка підтримує не більше ' + st.ledMax + '. Побудувати таку схему не можна.';
  } else if (st.ledAm !== m.count) {
    text += ' На гірлянді зараз ' + st.ledAm + ': під час побудови кількість світлодіодів автоматично зміниться на ' + m.count + '.';
    build.disabled = false;
  } else {
    text += ' Кількість світлодіодів збігається з гірляндою.';
    build.disabled = false;
  }
  info.textContent = text;
}

async function hexLoadFile(file) {
  hex.map = null;
  hex.layout = null;
  hex.error = '';
  coordsClearUnder();
  if (file) {
    let text = '';
    try { text = await file.text(); } catch (e) { hex.error = 'Не вдалося прочитати файл.'; }
    if (!hex.error) {
      const r = parseHexMap(text, st ? st.ledMax : 0);
      if (r.error) hex.error = r.error;
      else { hex.map = r.map; hex.layout = layoutHexMap(r.map); }
    }
  }
  if (hex.error) toast(hex.error);
  hexInfo();
  if (hex.map && st && hex.map.count > st.ledMax) toast('Схема потребує ' + hex.map.count + ' світлодіодів: більше за межу прошивки (' + st.ledMax + ')');
}

async function hexBuild() {
  if (!hex.map || !st) return;
  const need = hex.map.count;
  if (need > st.ledMax) { toast('Схема потребує ' + need + ' світлодіодів: більше за межу прошивки (' + st.ledMax + ')'); hexInfo(); return; }
  const was = st.ledAm;
  if (was !== need) {
    await setLedAmount(need);   // число светодиодов берём из файла (ошибку покажет setParams)
    if (!st || st.ledAm !== need) { hexInfo(); return; }
  }
  await coordsLoad();   // число светодиодов берём с гирлянды: сохранение требует то же число
  if (coords.orig.length !== need) { toast('Кількість світлодіодів на гірлянді (' + coords.orig.length + ') не збігається зі схемою (' + need + ').'); hexInfo(); return; }
  coordsZoomFit();   // новая схема показывается целиком
  coords.pts = hex.layout.pts.map((p) => ({ x: p.x, y: p.y }));
  coords.under = hex.layout.outline;
  coords.underOnBoard = false;
  coords.est = new Set();
  coords.sel = 0;
  coordsSetDirty(true);
  coordsSync();
  coordsLedLight();
  hexInfo();
  toast('Схему побудовано: ' + need + ' світлодіодів' + (was !== need ? ' (кількість світлодіодів на гірлянді змінено: ' + was + ' → ' + need + ')' : '') + '. Перевір карту й натисни «Зберегти на гірлянду»', true);
}

function initHex() {
  $('hxFile').addEventListener('change', () => hexLoadFile($('hxFile').files[0] || null));
  $('hxBuild').addEventListener('click', hexBuild);
  $('hxOutline').addEventListener('change', coordsDraw);
  hexInfo();
}

async function spiralBuild() {
  await coordsLoad();   // число светодиодов берём с гирлянды: сохранение требует то же число
  const { counts, gap } = spiralRead();
  const r = spiralLayout(counts, coords.orig.length, gap);
  if (r.error) { toast(r.error); spiralInfo(); return; }
  try { localStorage.setItem(SPIRAL_KEY, JSON.stringify({ counts: spiral.counts, gap: $('spGap').value })); } catch (e) { /* не страшно */ }
  coordsClearUnder();   // другая схема: контур «сот» больше не подходит
  coordsZoomFit();
  coords.pts = r.pts.map((p) => ({ x: p.x, y: p.y }));
  coords.est = new Set();
  coords.sel = 0;
  coordsSetDirty(true);
  coordsSync();
  coordsLedLight();
  toast('Схему побудовано: рядів ' + r.rows.length + '. Перевір карту й натисни «Зберегти на гірлянду»', true);
}

function spiralFlip() {
  if (!coords.pts.length) { toast('Карта поки порожня'); return; }
  let lo = 255, hi = 0;
  for (const p of coords.pts) { lo = Math.min(lo, p.y); hi = Math.max(hi, p.y); }
  if (coords.under.length) coords.under = flipOutline(coords.under, lo, hi);   // контур зеркалится вместе с точками
  coords.pts = flipVertical(coords.pts);
  coords.est = new Set(coords.est);
  coordsSetDirty(true);
  coordsSync();
  coordsLedLight();
  toast('Карту перевернуто по вертикалі. Перевір її та натисни «Зберегти на гірлянду»', true);
}

function initSpiral() {
  try {
    const v2 = JSON.parse(localStorage.getItem(SPIRAL_KEY) || 'null');
    const old = v2 ? null : JSON.parse(localStorage.getItem('gt-spiral') || 'null');   // прежняя версия: берём только ряды
    const saved = v2 || old;
    if (saved && Array.isArray(saved.counts) && saved.counts.length >= 1 && saved.counts.length <= 60) {
      spiral.counts = saved.counts.map((v) => String(v));
      if (v2 && Number(v2.gap) >= 0.2 && Number(v2.gap) <= 10) $('spGap').value = v2.gap;
    }
  } catch (e) { /* без сохранённого просто пустые поля */ }
  $('spAdd').addEventListener('click', () => {
    if (spiral.counts.length >= 60) return;
    const prev = spiral.counts[spiral.counts.length - 1];
    spiral.counts.push(prev);   // новый ряд начинается со значения предыдущего: правят только отличия
    spiralRender();
  });
  $('spDel').addEventListener('click', () => {
    if (spiral.counts.length > 1) spiral.counts.pop();
    spiralRender();
  });
  $('spGap').addEventListener('input', spiralInfo);
  $('spBuild').addEventListener('click', spiralBuild);
  $('spFlip').addEventListener('click', spiralFlip);
  document.addEventListener('gt-tab', (e) => { if (e.detail === 'coords') setTimeout(spiralInfo, 300); });
  spiralRender();
}

function initCoords() {
  const cv = $('cCanvas');
  const pos = (e) => { const r = cv.getBoundingClientRect(); return { x: e.clientX - r.left, y: e.clientY - r.top }; };
  // жесты: колесо мыши и два пальца - масштаб, перетаскивание пустого места при увеличении - сдвиг, перетаскивание точки - правка
  const two = () => {
    const [a, b] = Array.from(coords.pointers.values());
    return { dist: Math.hypot(a.x - b.x, a.y - b.y), mid: { x: (a.x + b.x) / 2, y: (a.y + b.y) / 2 } };
  };
  cv.addEventListener('wheel', (e) => {
    if (!coords.pts.length) return;
    e.preventDefault();   // страница не прокручивается, пока крутят колесо над картой
    const unit = e.deltaMode === 1 ? 16 : e.deltaMode === 2 ? 300 : 1;
    coordsZoom(Math.exp(-e.deltaY * unit * (e.ctrlKey ? 0.01 : 0.0015)), pos(e));
  }, { passive: false });
  cv.addEventListener('pointerdown', (e) => {
    if (!coords.view) return;
    const p = pos(e);
    coords.pointers.set(e.pointerId, p);
    try { cv.setPointerCapture(e.pointerId); } catch (err) { /* синтетическое событие */ }
    if (coords.pointers.size === 2) {   // второй палец: правка точки и сдвиг отменяются, начинается масштабирование
      coords.drag = false;
      coords.panning = null;
      coords.baseFrozen = null;
      coords.pinch = two();
      return;
    }
    if (coords.pointers.size > 2) return;
    const i = nearestPoint(coords.pts, p.x, p.y, coords.view, 24);
    if (i >= 0) {
      coords.baseFrozen = coords.base;
      coords.drag = true;
      coordsSelect(i);
    } else if (coords.zoom > ZOOM_MIN) {
      coords.panning = { x: p.x, y: p.y, pan: { x: coords.pan.x, y: coords.pan.y } };
    }
  });
  cv.addEventListener('pointermove', (e) => {
    const p = pos(e);
    if (coords.pointers.has(e.pointerId)) coords.pointers.set(e.pointerId, p);
    if (coords.pointers.size === 2 && coords.pinch) {
      const now = two();
      if (coords.pinch.dist > 0 && now.dist > 0) {
        const w = cv.clientWidth;
        const h = cv.clientHeight;
        const r = zoomAround(coords.zoom, coords.pan, now.dist / coords.pinch.dist, now.mid, w, h);
        // середина между пальцами ещё и тянет карту за собой
        coords.zoom = r.zoom;
        coords.pan = r.zoom > ZOOM_MIN ? clampPan(r.zoom, { x: r.pan.x + now.mid.x - coords.pinch.mid.x, y: r.pan.y + now.mid.y - coords.pinch.mid.y }, w, h) : r.pan;
        coordsZoomLabel();
        coordsDraw();
      }
      coords.pinch = now;
      return;
    }
    if (coords.drag) {
      const w = toWorld(p.x, p.y, coords.view);
      coordsEdit(coords.sel, w.x, w.y);
    } else if (coords.panning) {
      coords.pan = clampPan(coords.zoom, { x: coords.panning.pan.x + p.x - coords.panning.x, y: coords.panning.pan.y + p.y - coords.panning.y }, cv.clientWidth, cv.clientHeight);
      coordsDraw();
    }
  });
  const end = (e) => {
    coords.pointers.delete(e.pointerId);
    if (coords.pointers.size < 2) coords.pinch = null;
    if (coords.pointers.size === 0) {
      coords.drag = false;
      coords.panning = null;
      coords.baseFrozen = null;
    }
  };
  cv.addEventListener('pointerup', end);
  cv.addEventListener('pointercancel', end);
  $('cZoomIn').addEventListener('click', () => coordsZoom(1.5));
  $('cZoomOut').addEventListener('click', () => coordsZoom(1 / 1.5));
  $('cZoomFit').addEventListener('click', coordsZoomFit);
  $('cPrev').addEventListener('click', () => coordsSelect(coords.sel - 1));
  $('cNext').addEventListener('click', () => coordsSelect(coords.sel + 1));
  $('cIdx').addEventListener('change', () => {
    const v = parseInt($('cIdx').value, 10);
    if (!isNaN(v)) coordsSelect(Math.max(1, Math.min(v, coords.pts.length)) - 1);
  });
  for (const [id, axis] of [['cX', 'x'], ['cY', 'y']]) {
    $(id).addEventListener('change', () => {
      const v = parseInt($(id).value, 10);
      const p = coords.pts[coords.sel];
      if (isNaN(v) || !p) { coordsSync(); return; }
      coordsEdit(coords.sel, axis === 'x' ? v : p.x, axis === 'y' ? v : p.y);
    });
  }
  $('cLine').addEventListener('change', coordsDraw);
  $('cSave').addEventListener('click', coordsSave);
  $('cUndo').addEventListener('click', () => {
    if (!coords.underOnBoard) coordsClearUnder();   // на гирлянде другая карта: контур несохранённой схемы к ней не относится
    coords.pts = coords.orig.map((p) => ({ x: p.x, y: p.y }));
    coords.est = new Set();
    coordsSetDirty(false);
    coordsSync();
  });
  window.addEventListener('resize', coordsDraw);
  document.addEventListener('visibilitychange', () => { if (document.hidden) coordsLedOff(); });
  document.addEventListener('gt-tab', async (e) => {
    if (e.detail === 'coords') {
      if (!coords.dirty) await coordsLoad(); else coordsSync();
      coordsLedLight();
    } else {
      coordsLedOff();
    }
  });
}

// ---------- вкладка «Калибровка» (по видео) ----------
const vc = { st: null, timer: 0, abort: null, analyzing: false };

const PHASE_TEXT = {
  idle: 'Серію не запущено.',
  wait: 'Вмикай запис відео: серія почнеться через',
  dark: 'Серія починається: темна пауза…',
  flash: 'Спалах-маркер (потрібен для синхронізації).',
  gap: 'Пауза перед серією…',
  seq: 'Триває серія: світлодіод',
  end: 'Серію завершено, знімай ще секунду…',
};

function vcTotalSec(delay, step, n, p) {
  return delay + (p.dark + p.flash + p.gap + p.end) / 1000 + (n * step) / 1000;
}

function vcRenderEstimate() {
  const p = vc.st;
  if (!p) return;
  const total = vcTotalSec(Number($('vDelay').value) || 0, Number($('vStep').value) || p.step, p.n, p);
  $('vEstimate').textContent = 'Світлодіодів: ' + p.n + '. Уся серія триватиме близько ' + Math.round(total) + ' с (відео буде такої самої довжини).';
}

function vcRenderStatus() {
  const p = vc.st;
  if (!p) return;
  let text = PHASE_TEXT[p.phase] || '';
  let frac = 0;
  if (p.run) {
    if (p.phase === 'wait') text += ' ' + Math.max(0, Math.ceil((p.delay * 1000 - p.e) / 1000)) + ' с';
    if (p.phase === 'seq') text += ' ' + (p.i + 1) + ' з ' + p.n;
    frac = Math.min(1, p.e / p.total);
  }
  $('vStatus').textContent = text;
  $('vBar').style.width = Math.round(frac * 100) + '%';
  $('vStart').disabled = !!p.run;
  $('vStop').disabled = !p.run;
}

async function vcRefresh() {
  try {
    vc.st = await api.get('/api/vcalib');
    if (!vc.stepEdited && !vc.st.run) $('vStep').value = vc.st.step;
    vcRenderStatus();
    vcRenderEstimate();
    clearTimeout(vc.timer);
    if (vc.st.run || document.getElementById('tab-vcalib').classList.contains('active')) vc.timer = setTimeout(vcRefresh, vc.st.run ? 400 : 2000);
  } catch (e) {
    clearTimeout(vc.timer);
    vc.timer = setTimeout(vcRefresh, 3000);
  }
}

// кадр видео в нужный момент: перемотка и копирование в маленький холст (серый).
// После события seeked браузер может ещё не вывести новый кадр - тогда drawImage рисует прежний (из-за этого
// терялись отдельные светодиоды). Поэтому ждём показа кадра (requestVideoFrameCallback) и дополнительно
// перепроверяем: кадр, побитово совпавший с предыдущим при другом времени, считается устаревшим и снимается заново.
function videoSampler(video, width) {
  const ratio = video.videoHeight / video.videoWidth;
  const w = width;
  const h = Math.max(2, Math.round(width * ratio));
  const cv = document.createElement('canvas');
  cv.width = w;
  cv.height = h;
  const g = cv.getContext('2d', { willReadFrequently: true });
  const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
  let last = null;
  let lastT = -1;

  function grab() {
    g.drawImage(video, 0, 0, w, h);
    const d = g.getImageData(0, 0, w, h).data;
    const gray = new Float32Array(w * h);
    for (let i = 0, j = 0; i < gray.length; i++, j += 4) gray[i] = 0.299 * d[j] + 0.587 * d[j + 1] + 0.114 * d[j + 2];
    return gray;
  }
  const same = (a, b) => { for (let i = 0; i < a.length; i++) if (a[i] !== b[i]) return false; return true; };

  return async (t) => {
    const target = Math.max(0, Math.min(video.duration - 0.001, t));
    if (Math.abs(video.currentTime - target) > 1e-4) {
      await new Promise((resolve) => {
        const done = () => { video.removeEventListener('seeked', done); clearTimeout(to); resolve(); };
        const to = setTimeout(done, 4000);   // некоторые браузеры не присылают seeked
        video.addEventListener('seeked', done);
        video.currentTime = target;
      });
      if (video.requestVideoFrameCallback) {
        await new Promise((resolve) => {
          const to = setTimeout(resolve, 250);
          video.requestVideoFrameCallback(() => { clearTimeout(to); resolve(); });
        });
      } else {
        await sleep(40);
      }
    }
    let gray = grab();
    for (let retry = 0; retry < 3 && last && Math.abs(target - lastT) > 0.05 && same(gray, last); retry++) {
      await sleep(60);   // кадр не обновился: даём браузеру вывести его
      gray = grab();
    }
    last = gray;
    lastT = target;
    return { w, h, g: gray };
  };
}

async function openVideo(file) {
  const video = document.createElement('video');
  video.muted = true;
  video.playsInline = true;
  video.preload = 'auto';
  const url = URL.createObjectURL(file);
  video.src = url;
  await new Promise((resolve, reject) => {
    video.onloadedmetadata = resolve;
    video.onerror = () => reject(new Error('Не вдалося відкрити відео: цей браузер не підтримує формат'));
  });
  if (video.readyState < 2) {   // ждём первый кадр: иначе перемотка в 0 вернёт пустой (чёрный) кадр
    await new Promise((resolve) => {
      const to = setTimeout(resolve, 5000);
      video.onloadeddata = () => { clearTimeout(to); resolve(); };
    });
  }
  if (!isFinite(video.duration)) {   // у некоторых роликов (запись из браузера) длина неизвестна до перемотки в конец
    await new Promise((resolve) => {
      video.ontimeupdate = () => { video.ontimeupdate = null; resolve(); };
      video.currentTime = 1e7;
    });
    video.currentTime = 0;
  }
  if (!video.videoWidth) throw new Error('У файлі немає відео');
  return { video, url };
}

// результат разбора (видео или живая камера) -> редактор координат; возвращает сводку для строки состояния
async function vcApplyResult(res) {
  const grid = toGridCoords(res.points, res.w);
  const est = [];
  res.points.forEach((q, i) => { if (q.est) est.push(i); });
  await coordsApplyResult(grid, est);
  showTab('coords');
  return 'Знайдено світлодіодів: ' + res.found + ' з ' + res.total + (est.length ? ' (решту оцінено за сусідами)' : '') + '. Перевір точки та збережи.';
}

async function vcAnalyze() {
  const file = $('vFile').files[0];
  if (!file || vc.analyzing) return;
  const p = vc.st;
  const step = Number($('vStep').value);
  if (!p || !(step >= 60 && step <= 1000)) { toast('Укажи крок серії від 60 до 1000 мс'); return; }
  vc.analyzing = true;
  vc.abort = { aborted: false };
  $('vAnalyze').disabled = true;
  $('vCancel').hidden = false;
  $('vResult').textContent = 'Відкриваю відео…';
  $('vBar2').style.width = '0%';
  let opened = null;
  try {
    opened = await openVideo(file);
    const sample = videoSampler(opened.video, 320);
    const res = await analyzeVideo(sample, opened.video.duration, { n: p.n, step, flash: p.flash, gap: p.gap }, (stage, done, total) => {
      const base = stage === 'marker' ? 0 : 0.35;
      const span = stage === 'marker' ? 0.35 : 0.65;
      $('vBar2').style.width = Math.round((base + span * (done / total)) * 100) + '%';
      $('vResult').textContent = stage === 'marker' ? 'Шукаю спалах-маркер…' : 'Шукаю світлодіоди: ' + done + ' з ' + total;
    }, vc.abort);
    $('vBar2').style.width = '100%';
    $('vResult').textContent = await vcApplyResult(res);
    toast('Відео розібрано: перевір точки й натисни «Зберегти»', true);
  } catch (e) {
    $('vResult').textContent = e.message;
    toast(e.message);
  } finally {
    if (opened) { URL.revokeObjectURL(opened.url); opened.video.removeAttribute('src'); opened.video.load(); }
    vc.analyzing = false;
    $('vCancel').hidden = true;
    $('vAnalyze').disabled = !$('vFile').files.length;
  }
}

function initVcalib() {
  $('vStart').addEventListener('click', async () => {
    try {
      vc.st = await api.post('/api/vcalib/start', { delay: $('vDelay').value, step: $('vStep').value });
      vcRenderStatus();
      vcRefresh();
    } catch (e) {
      toast(e.message === 'busy' ? 'Серія вже триває' : e.message);
    }
  });
  $('vStop').addEventListener('click', async () => {
    try { vc.st = await api.post('/api/vcalib/stop'); vcRenderStatus(); } catch (e) { toast(e.message); }
  });
  for (const id of ['vDelay', 'vStep']) {
    $(id).addEventListener('input', () => { if (id === 'vStep') vc.stepEdited = true; vcRenderEstimate(); });
  }
  $('vFile').addEventListener('change', () => { $('vAnalyze').disabled = !$('vFile').files.length || vc.analyzing; });
  $('vAnalyze').addEventListener('click', vcAnalyze);
  $('vCancel').addEventListener('click', () => { if (vc.abort) vc.abort.aborted = true; });
  document.addEventListener('gt-tab', (e) => { if (e.detail === 'vcalib') vcRefresh(); });
}

// ---------- живая камера (только в приложении для Android: window.GTApp.camera*, docs/ANDROID_APP.md) ----------
// Приложение снимает яркость кадров и хранит запись у себя; разбор - тот же analyzeVideo, что для видео из файла
const live = { timer: 0, running: false, abort: null, note: '' };   // note - итог последней съёмки: остаётся на экране, пока не начнут новую
const LIVE_DELAY_SEC = 2;   // пауза до серии: запись уже идёт, телефон не трогают

function liveAvailable() {
  return typeof window !== 'undefined' && !!window.GTApp && typeof window.GTApp.cameraStart === 'function';
}

function liveStatus() {
  try { return JSON.parse(window.GTApp.cameraStatus()); } catch (e) { return { state: 'off' }; }
}

const liveSleep = (ms) => new Promise((r) => setTimeout(r, ms));

function liveB64(b64) {
  const bin = atob(b64);
  const a = new Uint8Array(bin.length);
  for (let i = 0; i < a.length; i++) a[i] = bin.charCodeAt(i);
  return a;
}

// кадр -> холст; для показа растягиваем яркость (в тёмной комнате кадр почти чёрный)
function liveDraw(gray, w, h) {
  const cv = $('lvCanvas');
  if (cv.width !== w || cv.height !== h) { cv.width = w; cv.height = h; }
  const hist = new Uint32Array(256);
  for (let i = 0; i < gray.length; i++) hist[gray[i]]++;
  let acc = 0;
  let hi = 255;
  for (let v = 255; v >= 0; v--) { acc += hist[v]; if (acc > gray.length * 0.002) { hi = v; break; } }
  const k = 255 / Math.max(hi, 40);
  const g = cv.getContext('2d');
  const img = g.createImageData(w, h);
  for (let i = 0, j = 0; i < gray.length; i++, j += 4) {
    const v = Math.min(255, gray[i] * k);
    img.data[j] = img.data[j + 1] = img.data[j + 2] = v;
    img.data[j + 3] = 255;
  }
  g.putImageData(img, 0, 0);
}

const LIVE_TEXT = {
  off: 'Камеру вимкнено.',
  asking: 'Дозволь доступ до камери…',
  starting: 'Запускаю камеру…',
  ready: 'Камера готова. Перевір, що вся гірлянда в кадрі, і вимкни світло.',
};

function liveRender() {
  const st = liveStatus();
  const on = st.state === 'ready';
  $('lvCam').textContent = st.state === 'off' || st.state === 'error' ? 'Увімкнути камеру' : 'Вимкнути камеру';
  $('lvCam').disabled = live.running;
  $('lvStart').disabled = !on || live.running;
  $('lvCanvas').hidden = !(on || live.running);
  if (!live.running) $('lvStatus').textContent = live.note || (st.state === 'error' ? st.message : (st.message && st.state === 'off' ? st.message : LIVE_TEXT[st.state] || ''));
  if (on || live.running) {
    const b64 = window.GTApp.cameraLatest();
    if (b64 && st.w && st.h) liveDraw(liveB64(b64), st.w, st.h);
  }
}

// опрос состояния и показ кадра, пока открыта вкладка «Калибровка» и камера не выключена
function liveTick() {
  clearTimeout(live.timer);
  if (!liveAvailable()) return;
  try { liveRender(); } catch (e) { /* страница может быть закрыта */ }
  const active = document.getElementById('tab-vcalib').classList.contains('active');
  const st = liveStatus();
  if (active && (st.state !== 'off' || live.running)) live.timer = setTimeout(liveTick, live.running ? 400 : 150);
}

// кадр записи в момент t (с) как {w, h, g}; изредка отдаём управление, чтобы работала полоса прогресса и отмена
function liveSampler(w, h) {
  let n = 0;
  return async (t) => {
    if (++n % 25 === 0) await liveSleep(0);
    const b64 = window.GTApp.cameraFrameAt(t);
    const a = b64 ? liveB64(b64) : null;
    if (!a || a.length !== w * h) throw new Error('Немає кадру камери: запис пошкоджений, повтори зйомку');
    const g = new Float32Array(w * h);
    for (let i = 0; i < g.length; i++) g[i] = a[i];
    return { w, h, g };
  };
}

async function liveRun() {
  if (live.running || !liveAvailable()) return;
  const step = Number($('vStep').value);
  if (!(step >= 60 && step <= 1000)) { toast('Укажи крок серії від 60 до 1000 мс'); return; }
  if (liveStatus().state !== 'ready') { toast('Спочатку увімкни камеру'); return; }
  live.running = true;
  live.note = '';
  live.abort = { aborted: false };
  $('lvCancel').hidden = false;
  $('lvBar').style.width = '0%';
  liveRender();
  liveTick();
  let started = false;
  try {
    vc.st = await api.get('/api/vcalib');
    const p = vc.st;
    $('lvStatus').textContent = 'Знімаю серію, не рухай телефон…';
    window.GTApp.cameraRecord(true);
    vc.st = await api.post('/api/vcalib/start', { delay: LIVE_DELAY_SEC, step });
    started = true;
    vcRenderStatus();
    vcRefresh();
    const total = vcTotalSec(LIVE_DELAY_SEC, step, p.n, p);
    const t0 = Date.now();
    // ждём конца серии на гирлянде (она сама возвращает эффекты); камера должна оставаться включённой
    while (!live.abort.aborted) {
      await liveSleep(250);
      const cs = liveStatus();
      if (cs.state !== 'ready') throw new Error(cs.message || 'Камера вимкнулася під час зйомки');
      if (!cs.rec) throw new Error(cs.message || 'Запис зупинився');
      $('lvBar').style.width = Math.min(60, Math.round(((Date.now() - t0) / 1000 / total) * 60)) + '%';
      if (vc.st && !vc.st.run && Date.now() - t0 > 1500) break;
      if (Date.now() - t0 > (total + 30) * 1000) throw new Error('Серія не закінчилася вчасно: перевір зв’язок із гірляндою');
    }
    window.GTApp.cameraRecord(false);
    started = false;
    if (live.abort.aborted) throw new Error('Перервано');
    const info = liveStatus();
    if (info.frames < 10) throw new Error('Камера дала замало кадрів (' + info.frames + ')');
    $('lvStatus').textContent = 'Розбираю запис…';
    const sample = liveSampler(info.w, info.h);
    const res = await analyzeVideo(sample, info.ms / 1000, { n: p.n, step, flash: p.flash, gap: p.gap }, (stage, done, tot) => {
      const base = stage === 'marker' ? 0.6 : 0.7;
      const span = stage === 'marker' ? 0.1 : 0.3;
      $('lvBar').style.width = Math.round((base + span * (done / tot)) * 100) + '%';
      $('lvStatus').textContent = stage === 'marker' ? 'Шукаю спалах-маркер…' : 'Шукаю світлодіоди: ' + done + ' з ' + tot;
    }, live.abort);
    $('lvBar').style.width = '100%';
    live.note = await vcApplyResult(res);
    $('lvStatus').textContent = live.note;
    toast('Запис розібрано: перевір точки й натисни «Зберегти»', true);
  } catch (e) {
    live.note = e.message;
    $('lvStatus').textContent = e.message;
    toast(e.message);
    if (started) {
      try { window.GTApp.cameraRecord(false); } catch (e2) { /* камера уже закрыта */ }
    }
  } finally {
    if (started || (vc.st && vc.st.run)) {
      try { vc.st = await api.post('/api/vcalib/stop'); vcRenderStatus(); } catch (e) { /* серия уже кончилась */ }
    }
    try { window.GTApp.cameraClear(); } catch (e) { /* нечего чистить */ }
    live.running = false;
    $('lvCancel').hidden = true;
    liveRender();
    liveTick();
  }
}

function initLive() {
  if (!liveAvailable()) return;
  $('liveCard').hidden = false;
  $('lvCam').addEventListener('click', () => {
    const st = liveStatus();
    live.note = '';
    if (st.state === 'off' || st.state === 'error') window.GTApp.cameraStart(); else window.GTApp.cameraStop();
    liveTick();
  });
  $('lvStart').addEventListener('click', liveRun);
  $('lvCancel').addEventListener('click', () => { if (live.abort) live.abort.aborted = true; });
  document.addEventListener('gt-tab', (e) => {
    if (e.detail === 'vcalib') { liveRender(); liveTick(); } else if (!live.running && liveStatus().state !== 'off') window.GTApp.cameraStop();   // ушли с вкладки - камеру освобождаем
  });
  liveRender();
}

// ---------- вкладка «Прошивка» (OTA) ----------
const ota = { st: null, timer: 0, busy: false };

// прошивка ESP8266 начинается с байта 0xE9; проверяем до загрузки, чтобы не гонять по сети заведомо неподходящий файл
async function otaCheckFile(file) {
  if (!file) return 'Вибери файл firmware.bin';
  if (file.size < 1024) return 'Файл замалий для прошивки';
  if (file.size > 1048576) return 'Файл більший за 1 МБ: для оновлення по повітрю прошивка має вміщуватися в розділ OTA';
  const first = new Uint8Array(await file.slice(0, 1).arrayBuffer());
  if (first[0] !== 0xE9) return 'Це не прошивка для ESP8266: файл має починатися з байта 0xE9. Потрібен firmware.bin, а не .elf чи .map';
  return '';
}

function otaRender() {
  guardRender();
  const s = ota.st;
  if (!s) return;
  const mm = Math.floor(s.left / 60);
  const ss = String(s.left % 60).padStart(2, '0');
  $('otaStatus').textContent = s.open ? 'Вікно оновлення відкрите: залишилося ' + mm + ':' + ss + '.' : 'Вікно закрите. Натисни кнопку на гірлянді три рази поспіль.';
  $('otaGo').disabled = !(s.open && $('otaFile').files.length) || ota.busy;
}

async function otaRefresh() {
  try {
    ota.st = await api.get('/api/ota');
    otaRender();
  } catch (e) { /* связь могла пропасть из-за перезагрузки */ }
  clearTimeout(ota.timer);
  if (document.getElementById('tab-ota').classList.contains('active') && !ota.busy) ota.timer = setTimeout(otaRefresh, 1000);
}

function otaSend(file, onProgress) {
  return new Promise((resolve, reject) => {
    const x = new XMLHttpRequest();   // fetch не умеет сообщать о ходе загрузки
    x.open('POST', '/update');
    x.setRequestHeader('X-Requested-With', 'GyverTwink');
    x.upload.onprogress = (e) => { if (e.lengthComputable) onProgress(e.loaded / e.total); };
    x.onload = () => {
      let j = {};
      try { j = JSON.parse(x.responseText); } catch (e) { /* не JSON */ }
      if (x.status === 200) { resolve(j); return; }
      const err = new Error(describeError(j.error, x.status));
      err.code = j.error;
      reject(err);
    };
    x.onerror = () => reject(new Error('Немає зв’язку з гірляндою під час завантаження'));
    const fd = new FormData();
    fd.append('firmware', file, file.name);
    x.send(fd);
  });
}

async function otaUpload() {
  const file = $('otaFile').files[0];
  const bad = await otaCheckFile(file);
  if (bad) { $('otaResult').textContent = bad; toast(bad); return; }
  if (!confirm('Прошити гірлянду файлом ' + file.name + ' (' + Math.round(file.size / 1024) + ' КБ)? Не вимикай живлення, поки триває запис.')) return;
  ota.busy = true;
  $('otaGo').disabled = true;
  $('otaBar').style.width = '0%';
  $('otaResult').textContent = 'Завантажую…';
  try {
    await otaSend(file, (f) => {
      $('otaBar').style.width = Math.round(f * 100) + '%';
      $('otaResult').textContent = 'Завантажую: ' + Math.round(f * 100) + '%';
    });
    $('otaBar').style.width = '100%';
    $('otaResult').textContent = 'Прошивку записано, гірлянда перезавантажується…';
    // ждём возвращения: сначала связь пропадает, потом гирлянда снова отвечает
    const old = st && st.fw;
    for (let i = 0; i < 60; i++) {
      await new Promise((r) => setTimeout(r, 1000));
      try {
        const s = await api.get('/api/state');
        if (i >= 2) {
          st = s;
          render(true);
          $('otaResult').textContent = 'Готово. Версія прошивки: ' + s.fw + (old && old !== s.fw ? ' (була ' + old + ')' : '') + '.';
          $('otaVer').textContent = s.fw;
          toast('Прошивку оновлено', true);
          break;
        }
      } catch (e) { /* ещё перезагружается */ }
      if (i === 59) $('otaResult').textContent = 'Гірлянда довго не відповідає. Зачекай хвилину й онови сторінку.';
    }
  } catch (e) {
    $('otaResult').textContent = e.message;
    toast(e.message);
  } finally {
    ota.busy = false;
    otaRefresh();
  }
}

function initOta() {
  $('otaFile').addEventListener('change', async () => {
    const msg = await otaCheckFile($('otaFile').files[0]);
    $('otaResult').textContent = msg;
    otaRender();
  });
  $('otaGo').addEventListener('click', otaUpload);
  document.addEventListener('gt-tab', (e) => {
    if (e.detail === 'ota') {
      if (st) $('otaVer').textContent = st.fw;
      otaRefresh();
    }
  });
}

// ---------- вкладка «Расписание» ----------
// Чистые функции (проверяются в web/test/schedule.test.mjs)
const pad2 = (n) => String(n).padStart(2, '0');
function minToTime(m) {
  return pad2(Math.floor(m / 60)) + ':' + pad2(m % 60);
}
// 'ЧЧ:ММ' -> минуты суток, -1 если не время
function timeToMin(s) {
  const m = /^(\d{1,2}):(\d{2})$/.exec(s || '');
  if (!m) return -1;
  const h = Number(m[1]);
  const mi = Number(m[2]);
  return h > 23 || mi > 59 ? -1 : h * 60 + mi;
}
function tzLabel(min) {
  const a = Math.abs(min);
  return 'UTC' + (min < 0 ? '−' : '+') + Math.floor(a / 60) + (a % 60 ? ':' + pad2(a % 60) : '');
}
// маска дней (бит 0 - понедельник) <-> массив из 7 флагов
const daysFromMask = (mask) => Array.from({ length: 7 }, (_, i) => !!((mask >> i) & 1));
const maskFromDays = (flags) => flags.reduce((m, f, i) => m | (f ? 1 << i : 0), 0);
// местное время из UTC (секунды) и пояса (минуты): 'ЧЧ:ММ:СС'
function clockText(utc, tzMin) {
  const t = Math.floor(utc + tzMin * 60);
  const s = ((t % 86400) + 86400) % 86400;
  return pad2(Math.floor(s / 3600)) + ':' + pad2(Math.floor(s / 60) % 60) + ':' + pad2(s % 60);
}
// градусы -> сотые доли с проверкой диапазона; null - не число или вне диапазона
function degToCenti(v, limit) {
  const n = typeof v === 'string' ? Number(v.replace(',', '.')) : v;
  if (v === '' || v === null || !Number.isFinite(n) || Math.abs(n) > limit) return null;
  return Math.round(n * 100);
}
const SRC_TEXT = { none: 'час не встановлено', ntp: 'час з інтернету (NTP)', manual: 'час зі сторінки, до перезавантаження гірлянди' };
function todayText(s) {
  if (!s.en) return 'Розклад вимкнено.';
  if (!s.synced) return 'Розклад не працює, доки не встановлено час.';
  const part = (m, what) => (m < 0 ? what + ': сьогодні немає' : what + ' о ' + minToTime(m));
  return 'Сьогодні: ' + part(s.onAt, 'увімкнеться') + ', ' + part(s.offAt, 'вимкнеться') + '.';
}

const sched = { st: null, fetched: 0, timer: 0, tick: 0, pending: 0 };   // pending: сколько отправок настроек в пути

function schedFill(force) {
  const s = sched.st;
  if (!s) return;
  if (sched.pending && !force) return;   // пользователь только что менял поля: устаревший ответ их не трогает (текущий придёт следом)
  setVal('sEn', s.en, force);
  setVal('sTz', s.tz / 60, force);
  const days = daysFromMask(s.days);
  document.querySelectorAll('#sDays input').forEach((el) => { el.checked = days[Number(el.dataset.day)]; });
  for (const [p, t, v] of [['On', s.onT, s.onV], ['Off', s.offT, s.offV]]) {
    setVal('s' + p + 'T', t, force);
    if (t === 0) setVal('s' + p + 'Time', minToTime(v), force);
    else setVal('s' + p + 'Off', v, force);
  }
  schedLayout();
  setVal('sLat', s.lat / 100, force);
  setVal('sLon', s.lon / 100, force);
  $('sToday').textContent = todayText(s);
  schedClock();
}

// какое поле показывать у события (время суток или смещение от солнца), подписи, блок координат
function schedLayout() {
  for (const p of ['On', 'Off']) {
    const t = Number($('s' + p + 'T').value);
    $('s' + p + 'Time').hidden = t !== 0;
    $('s' + p + 'Off').hidden = t === 0;
    $('s' + p + 'Label').textContent = (p === 'On' ? 'Увімкнення' : 'Вимкнення') + (t === 0 ? ': час' : ': хвилин від ' + (t === 1 ? 'заходу сонця' : 'світанку') + ' (− раніше)');
    $('s' + p + 'Label').htmlFor = t === 0 ? 's' + p + 'Time' : 's' + p + 'Off';
  }
  $('sGeo').hidden = Number($('sOnT').value) === 0 && Number($('sOffT').value) === 0;
}

// сменили тип события: поля сразу перестраиваются, пустым дают разумные значения
function schedTypeChanged(p) {
  const t = Number($('s' + p + 'T').value);
  if (t !== 0 && $('s' + p + 'Off').value === '') $('s' + p + 'Off').value = 0;
  if (t === 0 && !$('s' + p + 'Time').value) $('s' + p + 'Time').value = p === 'On' ? '18:00' : '23:00';
  schedLayout();
  schedSend();
}

function schedClock() {
  const s = sched.st;
  if (!s) return;
  $('sClock').textContent = s.synced
    ? clockText(s.utc + (Date.now() - sched.fetched) / 1000, s.tz) + ' (' + tzLabel(s.tz) + '), ' + SRC_TEXT[s.src]
    : 'Час не встановлено';
}

async function schedLoad() {
  try {
    sched.st = await api.get('/api/schedule');
    sched.fetched = Date.now();
    schedFill(false);
  } catch (e) { /* связь пропала: покажет значок */ }
}

// собрать настройки со страницы; null - что-то заполнено неверно (сообщение уже показано)
function schedCollect() {
  const bad = (msg) => { toast(msg); return null; };
  const tz = Math.round(Number($('sTz').value.replace(',', '.')) * 60);
  if ($('sTz').value === '' || !Number.isFinite(tz) || tz < -720 || tz > 840) return bad('Часовий пояс: від −12 до +14 годин');
  const p = { en: $('sEn').checked ? 1 : 0, tz, days: maskFromDays([...document.querySelectorAll('#sDays input')].map((e) => e.checked)) };
  for (const e of ['On', 'Off']) {
    const t = Number($('s' + e + 'T').value);
    p[e.toLowerCase() + 'T'] = t;
    if (t === 0) {
      const m = timeToMin($('s' + e + 'Time').value);
      if (m < 0) return bad('Укажи час ' + (e === 'On' ? 'увімкнення' : 'вимкнення'));
      p[e.toLowerCase() + 'V'] = m;
    } else {
      const o = Number($('s' + e + 'Off').value);
      if ($('s' + e + 'Off').value === '' || !Number.isInteger(o) || o < -240 || o > 240) return bad('Зміщення: ціле число хвилин від −240 до 240');
      p[e.toLowerCase() + 'V'] = o;
    }
  }
  const lat = degToCenti($('sLat').value, 90);
  const lon = degToCenti($('sLon').value, 180);
  if (!$('sGeo').hidden && (lat === null || lon === null)) return bad('Координати: широта від −90 до 90, довгота від −180 до 180');
  if (lat !== null && lon !== null) {
    p.lat = lat;
    p.lon = lon;
  }
  return p;
}

async function schedSend() {
  const p = schedCollect();
  if (!p) return;
  sched.pending++;
  try {
    sched.st = await api.post('/api/schedule', p);
    sched.fetched = Date.now();
  } catch (e) {
    toast(e.message);
    sched.pending--;
    schedLoad().then(() => schedFill(true));
    return;
  }
  sched.pending--;
  schedFill(false);
}

// время и часовой пояс этого устройства -> гирлянде (тихо - при автоматической отправке)
async function schedSyncTime(quiet) {
  try {
    const now = Math.floor(Date.now() / 1000);
    sched.st = await api.post('/api/time', { unix: now });
    sched.fetched = Date.now();
    if (!quiet) {
      const tz = -new Date().getTimezoneOffset();
      sched.st = await api.post('/api/schedule', { tz });
    }
    schedFill(true);
    toast(quiet ? 'Час гірлянди встановлено з цього пристрою' : 'Час і часовий пояс узято з цього пристрою', true);
  } catch (e) {
    toast(e.message);
  }
}

function initSched() {
  const send = debounced(schedSend, 500);
  $('sEn').addEventListener('change', schedSend);
  $('sOnT').addEventListener('change', () => schedTypeChanged('On'));
  $('sOffT').addEventListener('change', () => schedTypeChanged('Off'));
  // числа и время отправляются по завершении ввода (change), а не на каждую цифру
  for (const id of ['sTz', 'sOnTime', 'sOnOff', 'sOffTime', 'sOffOff', 'sLat', 'sLon']) {
    trackBusy($(id));
    $(id).addEventListener('change', send);
  }
  document.querySelectorAll('#sDays input').forEach((el) => el.addEventListener('change', schedSend));
  $('sSync').addEventListener('click', () => schedSyncTime(false));
  const poll = () => {
    clearTimeout(sched.timer);
    clearInterval(sched.tick);
    if (!document.getElementById('tab-sched').classList.contains('active')) return;
    sched.tick = setInterval(schedClock, 1000);   // часы идут между опросами
    schedLoad().finally(() => { sched.timer = setTimeout(poll, 5000); });
  };
  document.addEventListener('gt-tab', poll);
}

// при включённом расписании и неустановленном времени страница сама передаёт время (режим точки доступа)
function schedStart() {
  schedLoad().then(() => { if (sched.st && sched.st.en && !sched.st.synced) schedSyncTime(true); });
}

// ---------- защита токеном ----------
// допустимый токен (как в прошивке): 8-32 символа из латинских букв, цифр и . _ ~ -
const tokenValid = (s) => /^[A-Za-z0-9._~-]{8,32}$/.test(s);
// случайный токен без похожих символов (0/O, 1/l/I); rand - источник случайных байт (по умолчанию crypto)
function genToken(rand) {
  const alphabet = 'ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnpqrstuvwxyz23456789';
  const fill = rand || ((a) => crypto.getRandomValues(a));
  const limit = 256 - (256 % alphabet.length);   // отбрасываем хвост, чтобы символы выпадали равновероятно
  let out = '';
  while (out.length < 16) {
    const bytes = fill(new Uint8Array(32));
    for (const b of bytes) {
      if (b < limit && out.length < 16) out += alphabet[b % alphabet.length];
    }
  }
  return out;
}

function guardNeeded() {
  if (guardUi.needed) return;
  guardUi.needed = true;
  $('login').hidden = false;
  $('loginMsg').textContent = tokenGet() ? 'Збережений токен не підійшов (можливо, його змінили).' : '';
  $('loginToken').value = '';
  setTimeout(() => $('loginToken').focus(), 0);
}

// проверка доступа при загрузке: true - можно работать
async function guardInit() {
  try {
    const s = await api.get('/api/auth');
    if (s.on && !s.ok) {
      guardNeeded();
      if (s.locked) $('loginMsg').textContent = describeError('locked');
      return false;
    }
  } catch (e) { /* связи нет: дальше покажет значок, опрос продолжится */ }
  return true;
}

async function guardLogin() {
  const t = $('loginToken').value.trim();
  if (!tokenValid(t)) {
    $('loginMsg').textContent = 'Токен: 8–32 символи (латиниця, цифри, . _ ~ -).';
    return;
  }
  tokenSet(t);
  guardUi.needed = false;
  try {
    const s = await api.get('/api/auth');
    if (s.locked) throw new Error(describeError('locked'));
    if (s.on && !s.ok) throw new Error('Неправильний токен.');
  } catch (e) {
    tokenClear();
    guardUi.needed = true;
    $('loginMsg').textContent = e.message;
    return;
  }
  $('login').hidden = true;
  $('loginToken').value = '';
  startApp();
  refresh(true);
  const active = document.querySelector('#tabs button.active');
  if (active) document.dispatchEvent(new CustomEvent('gt-tab', { detail: active.dataset.tab }));
}

const guardCard = { st: null };

function guardRender() {
  const s = guardCard.st;
  if (!s) return;
  const win = ota.st ? !!ota.st.open : !!s.win;   // окно обслуживания то же, что для обновления прошивки
  $('gStatus').textContent = (s.on ? 'Захист увімкнено: для керування потрібен токен.' : 'Захист вимкнено: гірляндою може керувати будь-хто в цій мережі.') +
    (win ? ' Вікно змін відкрите.' : ' Вікно змін закрите.');
  $('gSave').disabled = !win;
  $('gClear').disabled = !(win && s.on);
  $('gUdp').checked = !!s.udpLock;
  $('gHint').textContent = !s.on ? '' : s.udpLock
    ? 'Застосунок не зможе керувати гірляндою, доки не матиме підтримки токена.'
    : 'Керування із застосунку (UDP) лишається відкритим для всіх у мережі: застосунок не вміє вводити токен. Закрий його, якщо захист важливіший.';
}

async function guardLoad() {
  try {
    guardCard.st = await api.get('/api/auth');
    guardRender();
  } catch (e) { /* связь пропала или нужен вход */ }
}

function initGuard() {
  $('loginGo').addEventListener('click', guardLogin);
  $('loginToken').addEventListener('keydown', (e) => { if (e.key === 'Enter') guardLogin(); });
  $('gGen').addEventListener('click', () => { $('gToken').value = genToken(); });
  $('gSave').addEventListener('click', async () => {
    const t = $('gToken').value.trim();
    if (!tokenValid(t)) {
      toast('Токен: 8–32 символи (латиниця, цифри, . _ ~ -)');
      return;
    }
    guardUi.saving = true;   // запросы, получившие отказ, пока токен меняется, подождут и повторятся с новым (см. api.call)
    try {
      await api.post('/api/auth', { token: t });
      tokenSet(t);   // эту страницу не разлогиниваем: она уже знает новый токен
      $('gToken').value = '';
      toast('Токен збережено. Запам’ятай його: він потрібен на інших пристроях', true);
    } catch (e) {
      toast(e.message);
    } finally {
      guardUi.saving = false;
    }
    guardLoad();
  });
  $('gClear').addEventListener('click', async () => {
    if (!confirm('Прибрати захист? Гірляндою зможе керувати будь-хто в цій мережі.')) return;
    try {
      await api.post('/api/auth', { token: '' });
      tokenClear();
      toast('Захист вимкнено', true);
    } catch (e) {
      toast(e.message);
    }
    guardLoad();
  });
  $('gUdp').addEventListener('change', async () => {
    try {
      await api.post('/api/auth', { udpLock: $('gUdp').checked ? 1 : 0 });
    } catch (e) {
      toast(e.message);
    }
    guardLoad();
  });
  document.addEventListener('gt-tab', (e) => { if (e.detail === 'ota') guardLoad(); });
}

// ---------- вкладки ----------
function showTab(name) {
  const more = $('moreTabs').querySelector('[data-tab="' + name + '"]') !== null;
  setMoreTabs(more);
  $('moreBtn').classList.toggle('active', more);
  for (const b of document.querySelectorAll('#tabs [data-tab]')) {
    b.classList.toggle('active', b.dataset.tab === name);
    b.setAttribute('aria-selected', b.dataset.tab === name ? 'true' : 'false');
  }
  for (const s of document.querySelectorAll('.tab')) s.classList.toggle('active', s.id === 'tab-' + name);
  document.dispatchEvent(new CustomEvent('gt-tab', { detail: name }));
}

function setMoreTabs(open) {
  $('moreTabs').hidden = !open;
  $('moreBtn').setAttribute('aria-expanded', String(open));
}

function initTabs() {
  for (const b of document.querySelectorAll('#tabs [data-tab]')) {
    b.addEventListener('click', () => showTab(b.dataset.tab));
  }
  $('moreBtn').addEventListener('click', () => setMoreTabs($('moreTabs').hidden));
}

// ---------- запуск ----------
// Внутри приложения для Android страница получает объект window.GTApp (docs/ANDROID_APP.md); в браузере его нет и ничего не меняется
function initApp() {
  const b = $('appSwitch');
  if (!b || typeof window === 'undefined' || !window.GTApp || typeof window.GTApp.changeDevice !== 'function') return;
  b.hidden = false;
  b.addEventListener('click', () => window.GTApp.changeDevice());
}

function init() {
  initApp();
  initTabs();
  initControl();
  initEffects();
  initScenes();
  initZones();
  initPlaylist();
  initStrip();
  initCoords();
  initSpiral();
  initHex();
  initVcalib();
  initLive();
  initOta();
  initSched();
  initGuard();
  // сеть - только после проверки доступа: с чужим токеном несколько запросов подряд заблокировали бы это устройство
  guardInit().then((ok) => { if (ok) startApp(); });
}

function startApp() {
  if (guardUi.started) return;
  guardUi.started = true;
  schedStart();
  stripStart();
  refresh();
  setInterval(refresh, 2000);
}

if (typeof document !== 'undefined') init();
if (typeof module !== 'undefined') module.exports = { segGaps, segOverlaps, EFFECT_NAMES, EFFECT_META, effScaleLabel, effHasDirection, effHasPalette, effectShortDesc, spiralLayout, flipVertical, zoomedView, zoomAround, clampPan, ZOOM_MIN, ZOOM_MAX, tokenValid, genToken, minToTime, timeToMin, tzLabel, daysFromMask, maskFromDays, clockText, degToCenti, todayText, debounced, describeError, fitBytes, hexToPoints, pointsToHex, fitView, toScreen, toWorld, nearestPoint, suspiciousPoints };
