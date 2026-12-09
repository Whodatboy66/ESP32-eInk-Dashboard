// The setup app's rarely used parts (stage 10 step 0, docs/plans/STAGE10_COMPLETE.md): loaded on
// demand from /extra.js: the help, the quick-start card, Diagnostics. Uses the helpers of app.js; its
// texts join I18N's when it loads. Kept out of the main bundle, which has to fit 61,440 bytes.
var EXTRA_TEXTS = {
  de: {
    backupExport: "Sichern",
    backupExportText: "Eine Datei mit den Profilen, dem Aussehen, den Einstellungen und den persönlichen Daten (Aufgaben, Notiz, Geburtstage, Countdowns). Ohne WLAN, Passwörter, Kalender- und Abfuhr-Links und Schlüssel.",
    backupDownload: "Datei herunterladen",
    backupImport: "Übertragen",
    backupImportText: "Eine gesicherte Datei auf dieses Gerät übernehmen. WLAN, Links und Schlüssel dieses Geräts bleiben.",
    backupPick: "Datei wählen",
    backupFrom: "Aus „{n}“ (Build {b}, {d})",
    backupParts: "Was übernommen wird",
    partProfiles: "Profile und Aussehen (ersetzt die eigenen Profile dieses Geräts)",
    partSettings: "Einstellungen (Ort, Zeitzone, Aktien, Kalender-Namen, Strom …)",
    partPersonal: "Aufgaben, Notiz, Geburtstage, Countdowns",
    backupApply: "Übernehmen",
    backupBad: "Diese Datei kommt nicht von dieser Anzeige (oder von einer neueren Firmware).",
    backupDone: "Übernommen.",
    backupWorking: "Übernehme…",
    cardHelp: "Hilfe: das ? in der App. Die ganze Anleitung: diesen Code scannen.",
    cardHotspot: "QR-Code des Hotspots",
    cardPrint: "Drucken",
    cardSetup: "Ohne WLAN (oder nach „Neu einrichten“): den Code mit der Handykamera scannen, in der App das WLAN wählen, fertig.",
    cardSetupT: "Einrichten",
    chartLabel: "Akkuspannung, letzte 7 Tage: {n} Werte, von {a} bis {b}, zuletzt {b}.",
    clearFail: "Löschen hat nicht geklappt. Versuche es noch einmal.",
    clearLog: "Protokoll löschen",
    clearQ: "Protokoll löschen?",
    clearText: "Das gespeicherte Protokoll auf dem Gerät wird gelöscht. Akkuverlauf und Einstellungen bleiben.",
    cleared: "Das Protokoll ist gelöscht.",
    clockNotSetLow: "Uhr nicht gestellt",
    copied: "Die gezeigten Zeilen wurden kopiert.",
    copy: "Kopieren",
    copyFail: "Kopieren geht hier nicht: nutze „Protokoll herunterladen“.",
    dAgo: "vor {n} T.",
    devClock: "Geräteuhr",
    downloadLog: "Protokoll herunterladen",
    freeMem: "Freier Speicher",
    hAgo: "vor {n} Std.",
    hatchNote: "Schraffiert: 3,0–4,16 V, ein Akku in Ruhe. Gefüllte Punkte: USB von einem Computer. Ein Wert pro Stunde.",
    helpGest: "Tippen: alles neu laden (mehrere Bildschirme: der nächste) · zweimal tippen: Geräte-Info und Update · 2 s halten: Neustart · 4 s halten: diese App.",
    helpGestT: "Die Taste",
    helpGuide: "die ganze Anleitung",
    helpMarks: "⚠ mit Text: ein Problem (was tun: Start-Tab) · „alt“ in einem Feld: diese Daten konnten länger nicht geladen werden · Punkte: welcher Bildschirm · „Nacht bis 06:00“: Ruhezeit.",
    helpMarksT: "Die Statusleiste",
    helpMore: "Alles Weitere:",
    helpQ: [["… kein WLAN da ist?", "Läuft der Router? 4 s halten: ohne WLAN öffnet die Anzeige ihren Hotspot; dort das WLAN wählen."], ["… sich die Anzeige nicht ändert?", "Einmal tippen. In der Ruhezeit wartet sie bis zum Morgen. Akku leer? Laden."], ["… der Akku schwach ist?", "Unter 20 % aktualisiert sie alle 15 Minuten, unter 5 % bittet sie ums Laden. Mit USB laden."], ["… die Uhrzeit falsch ist?", "Zeitzone auf dem Geräte-Tab prüfen; die Zeit kommt aus dem Internet."], ["… keine Updates kommen?", "Geräte-Tab → Updates: automatisch an? „Jetzt nach Updates suchen“."], ["… ein Fehler auf der Anzeige steht?", "Der Start-Tab nennt das Problem und was zu tun ist."]],
    helpWhat: "Was mache ich, wenn …",
    inH: "in {n} Std.",
    inMin: "in {n} Min.",
    justNow: "gerade eben",
    lastSync: "Letzter Zeitabgleich",
    linesNewest: "{m} Zeilen, neueste zuerst",
    log: "Protokoll",
    logEmpty: "Das Protokoll ist leer.",
    logFilter: "Zeilen zeigen mit",
    logFilterPh: "Zum Beispiel ICS oder WiFi",
    logNote: "„Protokoll herunterladen“ speichert das ganze Protokoll als Textdatei; die Liste zeigt die letzten 200 Zeilen.",
    measuredNone: "Gemessener Verbrauch: nach etwa 12 Stunden im Akkubetrieb (ohne Laden) hier.",
    measuredUse: "Gemessen: {p} % pro Tag ≈ {d} Tage pro Ladung (über {h} Std.)",
    memText: "{f} (niedrigster {m}, größter Block {l})",
    minAgo: "vor {n} Min.",
    nOfLines: "{n} von {m} Zeilen",
    never: "nie seit dem Einschalten",
    nextTry: ", nächster Versuch {t}",
    noBattery: ": am USB-Strom (kein Akku, oder ein voller am Ladegerät)",
    noDiag: "Das Gerät hat keine Diagnosedaten gesendet.",
    noHistory: "Noch kein Verlauf: ein Wert pro Stunde.",
    noLine: "Keine Zeile enthält „{f}“.",
    noSensor: "Diese Platine hat keinen Akku-Sensor.",
    notSet: "nicht gestellt",
    now: "jetzt",
    nowWifi: "Jetzt, mit WLAN an: {v}",
    old: "alt",
    refresh: "Aktualisieren",
    sag: " (das Funkmodul lässt die Spannung etwas absinken)",
    services: "Dienste",
    starts: "Starts seit dem Einschalten",
    thService: ["Dienst", "Zuletzt erfolgreich", "Fehler", "Nächster Versuch"],
    usbComputer: "USB von einem Computer.",
    wifiFails: "WLAN-Fehler",
    wifiOff: " (bei ausgeschaltetem WLAN{t})",
    wifiSignal: "WLAN-Signal",
    workingBat: "funktionierender Akku"
  },
  en: {
    backupExport: "Back up",
    backupExportText: "A file with the profiles, the look, the settings and the personal data (tasks, note, birthdays, countdowns). Without Wi-Fi, passwords, calendar and waste links, and keys.",
    backupDownload: "Download the file",
    backupImport: "Transfer",
    backupImportText: "Take a saved file onto this device. This device's Wi-Fi, links and keys stay.",
    backupPick: "Choose a file",
    backupFrom: "From \"{n}\" (build {b}, {d})",
    backupParts: "What is taken over",
    partProfiles: "Profiles and the look (replaces this device's own profiles)",
    partSettings: "Settings (place, time zone, stocks, calendar names, power …)",
    partPersonal: "Tasks, note, birthdays, countdowns",
    backupApply: "Take over",
    backupBad: "This file doesn't come from this display (or comes from a newer firmware).",
    backupDone: "Taken over.",
    backupWorking: "Taking over…",
    cardHelp: "Help: the ? in the app. The full guide: scan this code.",
    cardHotspot: "QR code of the hotspot",
    cardPrint: "Print",
    cardSetup: "Without Wi-Fi (or after \"Set up again\"): scan the code with the phone's camera, choose your Wi-Fi in the app, done.",
    cardSetupT: "Set up",
    chartLabel: "Battery voltage, last 7 days: {n} values, from {a} to {b}, the newest {b}.",
    clearFail: "Clearing didn't work. Try again.",
    clearLog: "Clear log",
    clearQ: "Clear the log?",
    clearText: "The stored log on the device is erased. The battery history and settings stay.",
    cleared: "The log is cleared.",
    clockNotSetLow: "clock not set",
    copied: "Copied the shown lines.",
    copy: "Copy",
    copyFail: "Copying didn't work here: use \"Download log\".",
    dAgo: "{n} d ago",
    devClock: "Device clock",
    downloadLog: "Download log",
    freeMem: "Free memory",
    hAgo: "{n} h ago",
    hatchNote: "Hatched: 3.0-4.16 V, a battery at rest. Filled dots: USB from a computer. One value per hour.",
    helpGest: "Tap: load everything again (several screens: the next one) · double tap: device info and update · hold 2 s: restart · hold 4 s: this app.",
    helpGestT: "The button",
    helpGuide: "the full guide",
    helpMarks: "⚠ with text: a problem (what to do: Start tab) · \"old\" in a box: its data couldn't be loaded for a while · dots: which screen · \"Night until 06:00\": quiet hours.",
    helpMarksT: "The status bar",
    helpMore: "Everything else:",
    helpQ: [["… there's no Wi-Fi?", "Is the router on? Hold 4 s: without Wi-Fi the display opens its hotspot; choose the network there."], ["… the screen doesn't change?", "Tap once. During the quiet hours it waits until the morning. Battery empty? Charge it."], ["… the battery is low?", "Below 20 % it updates every 15 minutes, below 5 % it asks to be charged. Charge with USB."], ["… the time is wrong?", "Check the time zone on the Device tab; the time comes from the internet."], ["… no updates come?", "Device tab → Updates: automatic on? \"Check for updates now\"."], ["… an error is on the screen?", "The Start tab names the problem and what to do."]],
    helpWhat: "What do I do when …",
    inH: "in {n} h",
    inMin: "in {n} min",
    justNow: "just now",
    lastSync: "Last time sync",
    linesNewest: "{m} lines, newest first",
    log: "Log",
    logEmpty: "The log is empty.",
    logFilter: "Show lines containing",
    logFilterPh: "For example ICS or WiFi",
    logNote: "Download log saves the whole stored log as a text file; the list shows the last 200 lines.",
    measuredNone: "Measured use: shown here after about 12 hours on battery (not charging).",
    measuredUse: "Measured: {p} % per day ≈ {d} days per charge (over {h} h)",
    memText: "{f} (lowest {m}, largest block {l})",
    minAgo: "{n} min ago",
    nOfLines: "{n} of {m} lines",
    never: "never since power-on",
    nextTry: ", next try {t}",
    noBattery: ": on USB power (no battery, or a full one on the charger)",
    noDiag: "The device sent no diagnostics.",
    noHistory: "No history yet: one value per hour.",
    noLine: "No line contains \"{f}\".",
    noSensor: "No battery sensor on this board.",
    notSet: "not set",
    now: "now",
    nowWifi: "Now, with Wi-Fi on: {v}",
    old: "old",
    refresh: "Refresh",
    sag: " (the radio makes the voltage sag a little)",
    services: "Services",
    starts: "Starts since power-on",
    thService: ["Service", "Last success", "Failures", "Next retry"],
    usbComputer: "USB from a computer.",
    wifiFails: "Wi-Fi failures",
    wifiOff: " (with Wi-Fi off{t})",
    wifiSignal: "Wi-Fi signal",
    workingBat: "working battery"
  }
};
if (typeof I18N !== 'undefined') {
  ['de', 'en'].forEach(function (l) { Object.keys(EXTRA_TEXTS[l]).forEach(function (k) { I18N.dict[l][k] = EXTRA_TEXTS[l][k]; }); });
}

// ---------- help and the quick-start card (stage 9 part C) ----------
function guideUrl() { return 'https://github.com/' + (S.state.device.repo || '') + '/blob/main/docs/' + (langNow() === 'en' ? 'GUIDE.md' : 'ANLEITUNG.md'); }
function helpView() {
  var close = btn(t('close'), function () { S.help = false; render(); focusF('help'); }, 'wide', { 'data-f': 'help-close' });
  return [lbl(t('helpTitle')), card(h('p', { class: 'big' }, t('helpGestT')), h('p', null, t('helpGest'))),
    card(h('p', { class: 'big' }, t('helpMarksT')), h('p', null, t('helpMarks'))),
    lbl(t('helpWhat')), card(t('helpQ').map(function (q) { return h('div', null, h('b', null, q[0]), h('p', { class: 'note' }, q[1])); })),
    card(h('p', null, t('helpMore'), ' ', h('a', { href: guideUrl(), target: '_blank', rel: 'noopener' }, t('helpGuide'))), close)];
}
function cardView() {
  var d = S.state.device, name = cur('device_name') || d.name || t('display');
  return [h('div', { class: 'qcard' },
      h('h2', null, name),
      h('div', { class: 'qrow' }, h('img', { src: '/api/qr.svg?kind=hotspot', alt: t('cardHotspot'), width: 120, height: 120 }),
        h('div', null, h('b', null, t('cardSetupT')), h('p', null, t('cardSetup')))),
      h('p', null, h('b', null, t('helpGestT')), ' ', t('helpGest')),
      h('div', { class: 'qrow' }, h('img', { src: '/api/qr.svg?kind=guide&lang=' + langNow(), alt: t('helpGuide'), width: 90, height: 90 }),
        h('p', null, t('cardHelp')))),
    h('div', { class: 'btns noprint' }, btn(t('close'), function () { S.card = false; render(); focusF('card'); }),
      btn(t('cardPrint'), function () { window.print(); }, 'pri'))];
}

// ---------- Diagnostics (Device tab) ----------
function loadDiag() {
  if (S.diag && S.diag.busy) return;  // one request at a time (the device answers them one by one)
  S.diag = { busy: true, data: S.diag && S.diag.data };
  render();
  api('GET', '/api/diagnostics', undefined, { timeout: 15000 }).then(function (r) {
    if (!(r.ok && r.battery)) {
      S.diag = { err: r.login ? '' : r.error || t('noDiag'), data: S.diag && S.diag.data };
      render();
      return;
    }
    // Build 99: the log comes as text from /api/log.txt (not inside the answer); the last 200 lines.
    S.diag = { data: r, busy: true };
    render();
    return api('GET', '/api/log.txt', undefined, { blob: true, timeout: 15000 }).then(function (l) {
      var done = function (text) {
        var lines = String(text || '').split('\n').filter(function (x) { return x.length; });
        r.log = r.log || lines.slice(-200);
        S.diag = { data: r };
        render();
      };
      if (l.ok && l.blob) l.blob.text().then(done); else done('');
    });
  });
}
// Relative times, against the device's clock.
function agoText(sec, now) {
  if (!sec) return t('never');
  if (!now) return t('clockNotSetLow');
  var s = now - sec;
  if (s < 60) return t('justNow');
  if (s < 3600) return t('minAgo', { n: Math.floor(s / 60) });
  if (s < 86400) return t('hAgo', { n: Math.floor(s / 3600) });
  return t('dAgo', { n: Math.floor(s / 86400) });
}
function inText(sec, now) {
  if (!sec) return t('none');
  if (!now) return t('clockNotSetLow');
  var s = sec - now;
  if (s <= 0) return t('now');
  if (s < 3600) return t('inMin', { n: Math.max(1, Math.ceil(s / 60)) });
  return t('inH', { n: Math.round(s / 3600) });
}
function volts(mv) { return num(mv / 1000, 2) + ' V'; }
function kb(b) { return Math.round((b || 0) / 1024) + ' KB'; }

function batteryNow(b) {
  if (!b.sensor) return t('noSensor');
  var s = volts(b.mv);
  if (b.plausible === false) s += t('noBattery');
  else if (b.percent >= 0) s += ', ' + b.percent + ' %';
  return s;
}
// The reading with Wi-Fi off (quietMv), when the device has one: shown first, the live one second.
function batteryLines(b, now) {
  if (!b.sensor || !(b.quietMv > 0)) return [batteryNow(b)];
  var q = volts(b.quietMv);
  if (b.quietMv < 3000 || b.quietMv >= 4165) q += t('noBattery');  // as BatteryCurve.h
  else if (b.quietPercent >= 0) q += ', ' + b.quietPercent + ' %';
  q += t('wifiOff', { t: b.quietAt ? ', ' + clockAt(b.quietAt, now) : '' });
  return [q, t('nowWifi', { v: volts(b.mv) }) + (b.plausible === false ? t('noBattery') : t('sag'))];
}

// Line chart of the battery history: x = last 7 days, y = 0-4.5 V, 3.0-4.16 V band hatched.
function batteryChart(hist, now) {
  var W = 340, H = 196, x0 = 34, x1 = 332, y0 = 8, y1 = 168, VMAX = 4500, DAY = 86400;
  var end = now || hist[hist.length - 1][0], start = end - 7 * DAY;
  function X(sec) { return (x0 + (sec - start) / (end - start) * (x1 - x0)).toFixed(1); }
  function Y(mv) { return (y1 - Math.max(0, Math.min(VMAX, mv)) / VMAX * (y1 - y0)).toFixed(1); }
  var s = '<defs><pattern id="hatch" width="6" height="6" patternUnits="userSpaceOnUse" patternTransform="rotate(45)">' +
    '<line x1="0" y1="0" x2="0" y2="6" stroke="#000" stroke-width="1" opacity=".35"/></pattern></defs>';
  s += '<rect x="' + x0 + '" y="' + Y(4160) + '" width="' + (x1 - x0) + '" height="' + (Y(3000) - Y(4160)).toFixed(1) + '" fill="url(#hatch)"/>';
  s += '<text x="' + (x0 + 4) + '" y="' + (+Y(4160) + 12) + '" font-size="10">' + esc(t('workingBat')) + '</text>';
  for (var v = 0; v <= 4; v++) {
    s += '<line x1="' + x0 + '" y1="' + Y(v * 1000) + '" x2="' + x1 + '" y2="' + Y(v * 1000) + '" stroke="#000" stroke-width="' + (v ? .5 : 1.5) + '"' + (v ? ' stroke-dasharray="2 3"' : '') + '/>' +
      '<text x="' + (x0 - 4) + '" y="' + (+Y(v * 1000) + 4) + '" font-size="11" text-anchor="end">' + v + ' V</text>';
  }
  var d = new Date(start * 1000);
  d.setHours(24, 0, 0, 0);
  for (var sec = d.getTime() / 1000; sec <= end; sec += DAY) {
    var day = new Date(sec * 1000);
    s += '<line x1="' + X(sec) + '" y1="' + y1 + '" x2="' + X(sec) + '" y2="' + (y1 + 5) + '" stroke="#000"/>' +
      '<text x="' + X(sec + DAY / 2) + '" y="' + (y1 + 18) + '" font-size="11" text-anchor="middle">' + (sec + DAY / 2 < end ? esc(dayShort(day.getDay())) : '') + '</text>';
  }
  var path = '', prev = 0;
  hist.forEach(function (p) {
    if (p[0] < start) return;
    path += (prev && p[0] - prev <= 3 * 3600 ? 'L' : 'M') + X(p[0]) + ' ' + Y(p[1]);
    prev = p[0];
  });
  s += '<path d="' + path + '" fill="none" stroke="#000" stroke-width="2" stroke-linejoin="round"/>';
  hist.forEach(function (p) {
    if (p[0] >= start && p[2]) s += '<circle cx="' + X(p[0]) + '" cy="' + Y(p[1]) + '" r="2.6" fill="#000"/>';
  });
  var last = hist[hist.length - 1];
  var label = t('chartLabel', { n: hist.length, a: volts(hist[0][1]), b: volts(last[1]) });
  return '<svg viewBox="0 0 ' + W + ' ' + H + '" role="img" aria-label="' + esc(label) + '" xmlns="http://www.w3.org/2000/svg">' + s + '</svg>';
}

// Log lines (oldest first) -> days, newest first, each day's lines newest first.
function logGroups(lines, filter) {
  var groups = [], g = { date: '', lines: [] }, f = (filter || '').toLowerCase();
  groups.push(g);
  (lines || []).forEach(function (l) {
    var m = /^--- (\d{4}-\d{2}-\d{2}) ---$/.exec(l);
    if (m) { g = { date: m[1], lines: [] }; groups.push(g); return; }
    if (!f || l.toLowerCase().indexOf(f) >= 0) g.lines.push(l);
  });
  return groups.filter(function (x) { return x.lines.length; }).reverse().map(function (x) { x.lines.reverse(); return x; });
}
function fillLog(el, count, lines, filter) {
  var groups = logGroups(lines, filter), n = 0, total = (lines || []).filter(function (l) { return !/^--- /.test(l); }).length;
  el.innerHTML = '';
  groups.forEach(function (g) {
    n += g.lines.length;
    if (g.date) el.appendChild(h('h3', { class: 'logd' }, g.date));
    el.appendChild(h('pre', null, g.lines.join('\n')));
  });
  if (!groups.length) el.appendChild(h('p', { class: 'note' }, total ? t('noLine', { f: filter }) : t('logEmpty')));
  count.textContent = filter ? t('nOfLines', { n: n, m: total }) : t('linesNewest', { m: total });
}
function legacyCopy(text) {
  var ta = h('textarea', { readonly: true, style: 'position:fixed;top:0;left:0;opacity:0' });
  ta.value = text;
  document.body.appendChild(ta);
  ta.select();
  var ok = false;
  try { ok = document.execCommand('copy'); } catch (e) { ok = false; }
  ta.remove();
  return ok;
}
function copyText(text) {
  if (navigator.clipboard && window.isSecureContext) {
    return navigator.clipboard.writeText(text).then(function () { return true; }, function () { return legacyCopy(text); });
  }
  return Promise.resolve(legacyCopy(text));
}
function canCopy() {
  return !!(navigator.clipboard && window.isSecureContext) || !!(document.queryCommandSupported && document.queryCommandSupported('copy'));
}

function diagPart() {
  var st = S.diag || {}, D = st.data, out = [];
  out.push(btn(st.busy ? t('loading') : t('refresh'), loadDiag, 'wide', { disabled: !!st.busy, 'data-f': 'diag-refresh' }));
  if (st.err) out.push(h('p', { class: 'err', role: 'alert' }, st.err));
  if (!D) {
    if (st.busy) out.push(h('p', { class: 'msg', role: 'status' }, spin(), t('asking')));
    return out;
  }
  var now = D.time || 0, b = D.battery || {}, hist = b.history || [];
  // battery
  var bl = batteryLines(b, now);
  out.push(h('h3', { class: 'dh' }, t('battery')), h('p', null, bl[0]), bl[1] ? h('p', { class: 'note' }, bl[1]) : null);
  if (b.usb) out.push(h('p', { class: 'note' }, t('usbComputer')));
  // Stage 8: the use the device measured itself (needs about 12 h on battery without charging).
  var m = b.measured || {};
  if (b.sensor) out.push(h('p', { class: m.valid ? 'big' : 'note' }, m.valid ?
    t('measuredUse', { p: String(m.pctPerDay).replace('.', langNow() === 'de' ? ',' : '.'), d: m.days, h: m.hours }) : t('measuredNone')));
  if (hist.length) out.push(h('div', { class: 'chart', html: batteryChart(hist, now) }), h('p', { class: 'note' }, t('hatchNote')));
  else out.push(h('p', { class: 'note' }, t('noHistory')));
  // services
  out.push(h('h3', { class: 'dh' }, t('services')));
  var rows = (D.services || []).map(function (s) {
    return h('tr', null, h('td', null, s.name || s.key, s.stale ? h('span', { class: 'tag' }, t('old')) : null),
      h('td', null, agoText(s.lastOk, now)), h('td', null, String(s.failures || 0)), h('td', null, inText(s.retryAt, now)));
  });
  out.push(h('div', { class: 'tblw' }, h('table', { class: 'tbl' },
    h('thead', null, h('tr', null, t('thService').map(function (x) { return h('th', { scope: 'col' }, x); }))),
    h('tbody', null, rows))));
  // the rest
  var known = {};
  (S.state.device.problems || []).forEach(function (p) { known[p.key] = p.text; });
  var probs = (D.problems || []).map(function (k) { return known[k] || k; });
  var w = D.wifi || {}, mem = D.heap || {};
  out.push(h('div', null,
    kv(t('wifiFails'), (w.failures || 0) + (w.retryAfter ? t('nextTry', { t: inText(w.retryAfter, now) }) : '')),
    w.rssi ? kv(t('wifiSignal'), w.rssi + ' dBm, ' + signalWord(w.rssi)) : null,
    kv(t('lastSync'), agoText(D.lastTimeSync, now)),
    kv(t('problems'), probs.length ? probs.join('; ') : t('none')),
    kv(t('freeMem'), t('memText', { f: kb(mem.free), m: kb(mem.minFree), l: kb(mem.largest) })),
    D.bootCount ? kv(t('starts'), String(D.bootCount)) : null,
    kv(t('devClock'), now ? dateTimeText(now) : t('notSet'))));
  // log (its lines are technical and stay as the device writes them)
  out.push(h('h3', { class: 'dh' }, t('log')));
  var logEl = h('div', { class: 'log' }), count = h('p', { class: 'note', 'aria-live': 'polite' });
  var fid = uid();
  var filter = h('input', { type: 'search', id: fid, value: S.logFilter || '', placeholder: t('logFilterPh'), autocomplete: 'off', autocapitalize: 'off',
    spellcheck: 'false', 'data-f': 'logfilter', oninput: function () { S.logFilter = filter.value; fillLog(logEl, count, D.log, filter.value.trim()); } });
  fillLog(logEl, count, D.log, (S.logFilter || '').trim());
  out.push(h('div', { class: 'f' }, h('label', { for: fid }, t('logFilter')), filter), count, logEl,
    h('div', { class: 'btns' },
      h('a', { class: 'btn', href: '/api/log.txt', download: 'dashboard-log.txt' }, t('downloadLog')),
      canCopy() ? btn(t('copy'), function () {
        var shown = logGroups(D.log, (S.logFilter || '').trim()).map(function (g) { return (g.date ? '--- ' + g.date + ' ---\n' : '') + g.lines.join('\n'); }).join('\n');
        copyText(shown).then(function (ok) { toast(ok ? t('copied') : t('copyFail')); });
      }, '', { 'data-f': 'logcopy' }) : null,
      btn(t('clearLog'), function () {
        ask(t('clearQ'), t('clearText'), t('clearLog'), function () {
          api('POST', '/api/log/clear', {}).then(function (r) {
            if (r.ok) { toast(t('cleared')); loadDiag(); }
            else if (!r.login) toast(r.error || t('clearFail'));
          });
        }, 'logclear');
      }, '', { 'data-f': 'logclear' })),
    h('p', { class: 'note' }, t('logNote')));
  return out;
}


// ---------- Back up and transfer (stage 10 step D) ----------
// Settings that don't travel: secrets (sent as {set} by the device), this device's name (its .local
// address), connection and hardware (battery size, pins), the update policy; the look goes with the profiles.
var EXPORT_SKIP = ['device_name', 'battery_mah', 'wifi_ssid', 'wifi_pass', 'mqtt_ip', 'mqtt_sn', 'mqtt_port', 'mqtt_pass', 'pkge_key', 'adb_key', 'ics',
  'bday_url', 'waste_url', 'school_url', 'pin_preset', 'pins', 'ota_auto', 'ota_beta',
  'screen_count', 'screen_layouts', 'screen_windows', 'screen_names', 'sleep_on', 'picture_on'];
function buildExport(state, data, date) {
  var s = state.settings || {}, settings = {};
  Object.keys(s).forEach(function (k) {
    var v = s[k];
    if (EXPORT_SKIP.indexOf(k) >= 0) return;
    if (v && typeof v === 'object' && !Array.isArray(v) && 'set' in v) return;  // a secret
    settings[k] = v;
  });
  var P = data.profiles || {};
  return {
    v: 1, kind: 'eink-dashboard', build: state.device.build, name: state.device.name, date: date, settings: settings,
    profiles: { own: (P.own || []).map(function (p) { return { name: p.name, look: p.look }; }), look: P.look },
    tasks: (data.tasks || {}).tasks || [], note: (data.note || {}).note || '', birthdays: (data.birthdays || {}).manual || [],
    countdowns: (data.countdowns || {}).countdowns || []
  };
}
// The calls an import makes, in this order: personal data, profiles, settings (last: they restart the
// device). null for a file of another kind or version.
function importSteps(f, parts) {
  if (!f || f.v !== 1 || f.kind !== 'eink-dashboard') return null;
  var out = [];
  if (parts.personal) {
    out.push({ method: 'PUT', path: '/api/tasks', body: { tasks: f.tasks || [] } });
    out.push({ method: 'PUT', path: '/api/notes', body: { note: f.note || '' } });
    out.push({ method: 'PUT', path: '/api/birthdays', body: { manual: f.birthdays || [] } });
    out.push({ method: 'PUT', path: '/api/countdowns', body: { countdowns: f.countdowns || [] } });
  }
  if (parts.profiles && f.profiles && f.profiles.look)
    out.push({ method: 'POST', path: '/api/profiles', body: { action: 'import', own: f.profiles.own || [], look: f.profiles.look } });
  if (parts.settings && f.settings) {
    var b = {};
    Object.keys(f.settings).forEach(function (k) { if (EXPORT_SKIP.indexOf(k) < 0) b[k] = f.settings[k]; });
    b.stay = true;
    out.push({ method: 'POST', path: '/api/settings', body: b });
  }
  return out;
}
function exportFile() {
  S.bk = { busy: true };
  render();
  // One after another: the device's server answers one request at a time.
  var paths = ['/api/tasks', '/api/notes', '/api/birthdays', '/api/countdowns', '/api/profiles?full=1'], got = [];
  var chain = paths.reduce(function (p, path) { return p.then(function () { return api('GET', path).then(function (r) { got.push(r); }); }); }, Promise.resolve());
  chain.then(function () {
    var r = got;
    S.bk = {};
    var bad = r.filter(function (x) { return !x.ok; })[0];
    if (bad) { S.bk.err = bad.error || t('didntWork'); render(); return; }
    var date = new Date().toISOString().slice(0, 10);
    var e = buildExport(S.state, { tasks: r[0], note: r[1], birthdays: r[2], countdowns: r[3], profiles: r[4] }, date);
    var a = document.createElement('a');
    a.href = URL.createObjectURL(new Blob([JSON.stringify(e, null, 1)], { type: 'application/json' }));
    a.download = 'dashboard-' + String(S.state.device.name || 'display').replace(/[^A-Za-z0-9äöüÄÖÜß-]+/g, '_') + '-' + date + '.json';
    document.body.appendChild(a);
    a.click();
    setTimeout(function () { URL.revokeObjectURL(a.href); a.remove(); }, 1000);
    render();
  });
}
function readImport(file) {
  var rd = new FileReader();
  rd.onload = function () {
    var f = null;
    try { f = JSON.parse(rd.result); } catch (e) { f = null; }
    S.bk = importSteps(f, {}) ? { file: f, parts: { profiles: true, settings: true, personal: true } } : { err: t('backupBad') };
    render();
  };
  rd.readAsText(file);
}
function runImport() {
  var steps = importSteps(S.bk.file, S.bk.parts) || [], i = 0;
  S.bk.busy = true;
  render();
  var next = function () {
    if (i >= steps.length) { S.bk = { msg: t('backupDone') }; location.reload(); return; }
    var st = steps[i++];
    api(st.method, st.path, st.body, { timeout: 20000 }).then(function (r) {
      if (!r.ok) { S.bk.busy = false; S.bk.err = r.error || t('didntWork'); render(); return; }
      if (st.path === '/api/settings') { restarting(r); return; }  // the device restarts into the app
      next();
    });
  };
  next();
}
function backupView() {
  var bk = S.bk || (S.bk = {}), f = bk.file;
  var close = btn(t('close'), function () { S.backup = false; S.bk = null; render(); focusF('backup'); }, 'wide', { 'data-f': 'backup-close' });
  var pick = h('input', { type: 'file', accept: '.json,application/json', 'aria-label': t('backupPick'),
    onchange: function (e) { if (e.target.files[0]) readImport(e.target.files[0]); e.target.value = ''; } });  // the same file again works too
  var imp = [h('p', null, t('backupImportText')), pick];
  if (f) {
    imp.push(h('p', { class: 'big' }, t('backupFrom', { n: f.name || '?', b: f.build || '?', d: f.date || '?' })),
      h('p', { class: 'fl', style: 'font-weight:650' }, t('backupParts')),
      ['profiles', 'settings', 'personal'].map(function (k) {
        return h('label', { class: 'row' }, h('input', { type: 'checkbox', checked: !!bk.parts[k], onchange: function (e) { bk.parts[k] = e.target.checked; } }),
          ' ', t('part' + k.charAt(0).toUpperCase() + k.slice(1)));
      }),
      btn(bk.busy ? t('backupWorking') : t('backupApply'), runImport, 'pri wide',
        { disabled: !!bk.busy || !(bk.parts.profiles || bk.parts.settings || bk.parts.personal) }));
  }
  if (bk.err) imp.push(h('p', { class: 'err', role: 'alert' }, bk.err));
  return [lbl(t('backupExport')), card(h('p', null, t('backupExportText')),
      btn(bk.busy && !f ? t('loading') : t('backupDownload'), exportFile, 'pri wide', { disabled: !!bk.busy })),
    lbl(t('backupImport')), card(imp), close];
}

var EXTRA = { helpView: helpView, cardView: cardView, diagPart: diagPart, loadDiag: loadDiag, backupView: backupView };
if (typeof module !== 'undefined') module.exports = { texts: EXTRA_TEXTS, buildExport: buildExport, importSteps: importSteps };
