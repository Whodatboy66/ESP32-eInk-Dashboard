// The on-demand parts (web/extra.js: help, quick-start card, Diagnostics, back-up) drawn together with
// the real app (web/app.js) and the dev mock's device answers, in a small stand-in for the browser page.
// app.js runs inside its own function, so extra.js must get the helpers it uses (btn, h, card, S …)
// from it; without them every part fails with a ReferenceError and the app shows "Lade…" for ever.
// The other web tests only load extra.js, they never draw a part.
'use strict';
const test = require('node:test');
const assert = require('node:assert');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const WEB = path.join(__dirname, '..', '..', 'web');

function fakeElement(tag) {
  const el = {
    tagName: String(tag).toUpperCase(), children: [], attributes: {}, style: {}, dataset: {}, className: '',
    value: '', checked: false, disabled: false, open: false, textContent: '',
    classList: { add() {}, remove() {}, toggle() {}, contains() { return false; } },
    appendChild(c) { this.children.push(c); return c; },
    insertBefore(c) { this.children.push(c); return c; },
    removeChild(c) { this.children = this.children.filter((x) => x !== c); return c; },
    replaceChildren() { this.children = []; },
    remove() {}, focus() {}, blur() {}, click() {}, scrollIntoView() {}, select() {},
    setAttribute(k, v) { this.attributes[k] = String(v); },
    getAttribute(k) { return k in this.attributes ? this.attributes[k] : null; },
    removeAttribute(k) { delete this.attributes[k]; },
    addEventListener() {}, removeEventListener() {},
    querySelector() { return null; }, querySelectorAll() { return []; },
    getBoundingClientRect() { return { top: 0, left: 0, width: 400, height: 20 }; },
    getContext() { return null; },
  };
  Object.defineProperty(el, 'innerHTML', { get() { return ''; }, set() { el.children = []; } });
  Object.defineProperty(el, 'childNodes', { get() { return el.children; } });
  Object.defineProperty(el, 'firstChild', { get() { return el.children[0] || null; } });
  return el;
}

// The page: layout.js, i18n.js, the mock, app.js, then extra.js (as the app loads it on demand).
function loadPage() {
  const root = fakeElement('div');
  const document = {
    title: '', activeElement: null, documentElement: fakeElement('html'), head: fakeElement('head'), body: fakeElement('body'),
    createElement: fakeElement, createTextNode: (s) => ({ nodeType: 3, textContent: String(s) }),
    getElementById: (id) => (id === 'app' ? root : null),
    querySelector: () => null, querySelectorAll: () => [], addEventListener() {}, removeEventListener() {},
  };
  const errors = [];
  const ctx = {
    document, console: { log() {}, warn() {}, error: (...a) => errors.push(a.join(' ')) }, JSON, AbortController, DOMException, Math, Date, Intl, Promise, URL, Blob, Response, Headers, TextEncoder, TextDecoder,
    // every timer 50 x faster, in the same order (the mock answers after 250 ms, a request times out after 10 s)
    setTimeout: (fn, ms) => setTimeout(() => { try { fn(); } catch (e) { errors.push(e); } }, (ms || 0) / 50),
    clearTimeout, setInterval: () => 0, clearInterval() {},
    location: { search: '', hash: '', href: 'http://dev/', hostname: 'dev', protocol: 'http:', reload() {} },
    navigator: { language: 'de-DE', languages: ['de-DE'], userAgent: 'node' },
    localStorage: { getItem: () => null, setItem() {}, removeItem() {} },
    sessionStorage: { getItem: () => null, setItem() {}, removeItem() {} },
    addEventListener() {}, removeEventListener() {}, scrollTo() {}, print() {}, pageYOffset: 0, innerWidth: 400,
    matchMedia: () => ({ matches: false, addEventListener() {} }), requestAnimationFrame: (f) => setTimeout(f, 0),
    fetch: () => new Promise(() => {}),
  };
  ctx.window = ctx;
  ctx.self = ctx;
  vm.createContext(ctx);
  for (const f of ['layout.js', 'i18n.js', 'dev/mock.js', 'app.js', 'extra.js'])
    vm.runInContext(fs.readFileSync(path.join(WEB, f), 'utf8'), ctx, { filename: f });
  return { ctx, errors };
}

const settle = () => new Promise((r) => setTimeout(r, 300));

test('every on-demand part draws with the app (no missing helper)', async () => {
  const { ctx, errors } = loadPage();
  await settle();  // the app has its state from the mock
  assert.deepStrictEqual(errors.map(String), []);
  assert.ok(ctx.EXTRA, 'extra.js defines EXTRA');
  for (const part of ['helpView', 'cardView', 'backupView']) {
    const node = ctx.EXTRA[part]();
    assert.ok(node, part + ' returns something to draw');
  }
  ctx.EXTRA.loadDiag();  // Diagnostics: the numbers, then the log (both from the mock)
  await settle();
  const diag = ctx.EXTRA.diagPart();
  assert.ok(diag, 'diagPart returns something to draw');
  assert.deepStrictEqual(errors.map(String), []);
});

// The static side: every name of app.js that extra.js uses (also on paths the drawing above doesn't reach,
// e.g. an import or a Diagnostics answer with problems) is in app.js's SHARED list, or S.
test('extra.js uses only what app.js shares', () => {
  const strip = (s) => s.replace(/"(?:[^"\\\n]|\\.)*"|'(?:[^'\\\n]|\\.)*'/g, '""').replace(/\/\/.*$/gm, '');
  const ex = strip(fs.readFileSync(path.join(WEB, 'extra.js'), 'utf8'));
  const appSrc = fs.readFileSync(path.join(WEB, 'app.js'), 'utf8');
  const app = strip(appSrc);
  const decl = (s) => new Set([...s.matchAll(/\bfunction\s+([A-Za-z_$][\w$]*)/g), ...s.matchAll(/\b(?:var|let|const)\s+([A-Za-z_$][\w$]*)/g),
    ...s.matchAll(/,\s*([A-Za-z_$][\w$]*)\s*=(?!=)/g)].map((m) => m[1]));
  const own = decl(ex);
  const params = new Set([...ex.matchAll(/function\s*[\w$]*\s*\(([^)]*)\)/g)].flatMap((m) => m[1].split(',').map((x) => x.trim()).filter(Boolean)));
  const fromApp = [...new Set([...ex.matchAll(/(?<![.\w$])([A-Za-z_$][\w$]*)(?![\w$])(?!\s*:)/g)].map((m) => m[1]))]
    .filter((n) => decl(app).has(n) && !own.has(n) && !params.has(n));
  const shared = new Set([...appSrc.match(/var SHARED = \{([^}]*)\}/)[1].matchAll(/([A-Za-z_$][\w$]*):/g)].map((m) => m[1]).concat(['S']));
  assert.deepStrictEqual(fromApp.filter((n) => !shared.has(n)), []);
});

// The version as people see it: "v0.9 (Build 102)" on the Device tab, the update as "Version v1.0 ist verfügbar".
test('the app shows the version with a "v"', async () => {
  const { ctx, errors } = loadPage();
  await settle();
  const text = (n) => (n.nodeType === 3 ? n.textContent : (n.children || []).map(text).join(' '));
  ctx.S.tab = 'device';
  ctx.render();
  const device = text(ctx.document.getElementById('app'));
  assert.match(device, /v0\.9 \(Build 102\)/);
  ctx.S.tab = 'home';
  ctx.render();
  assert.match(text(ctx.document.getElementById('app')), /Version v1\.0 ist verfügbar/);
  assert.deepStrictEqual(errors.map(String), []);
});

// An update the device knows by its build only (no version text): the Home tab still offers it.
test('an update without a version text is still offered', async () => {
  const { ctx, errors } = loadPage();
  await settle();
  const text = (n) => (n.nodeType === 3 ? n.textContent : (n.children || []).map(text).join(' '));
  ctx.S.state.device.updateAvailable = '';
  ctx.S.tab = 'home';
  ctx.render();
  assert.match(text(ctx.document.getElementById('app')), /Ein Update ist verfügbar/);
  assert.deepStrictEqual(errors.map(String), []);
});
