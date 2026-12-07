// Tests of web/extra.js (stage 10 step D): the export holds no secret and nothing device-specific;
// an import becomes the right calls, settings last (they restart the device).
// Run: node --test tests/web/
'use strict';
const test = require('node:test');
const assert = require('node:assert');
const X = require('../../web/extra.js');

const state = {
  device: { name: 'Küche', build: 100 },
  settings: {
    device_name: 'Küche', battery_mah: 2000, wifi_ssid: 'Home', wifi_pass: { set: true }, timezone: 'Europe/Berlin', weather_loc: 'Berlin, DE',
    stocks: 'EUNL.DE:MSCI World', ics: [{ set: true }, { set: false }, { set: false }], ics_names: ['Familie', '', ''],
    bday_url: { set: true, google: true }, waste_url: { set: true }, school_url: 'https://school.example/ferien.ics',
    pkge_key: { set: true }, adb_key: { set: false }, mqtt_ip: '192.168.1.50', mqtt_sn: '01S00A', mqtt_port: 8883,
    mqtt_pass: { set: true }, pin_preset: 'esp32c6_firebeetle', pins: { epd_cs: 1 }, ota_auto: true, ota_beta: false,
    clock_24h: true, clock_interval: 5, quiet_enabled: true, quiet_from: '23:00', quiet_to: '06:00', lang: 'de',
    screen_count: 2, screen_layouts: ['privacy', '', ''], sleep_on: true, picture_on: true
  }
};
const data = {
  tasks: { tasks: [{ title: 'Milch', due: '', prio: 2, done: false }] }, note: { note: 'Hallo' },
  birthdays: { manual: [{ name: 'Anna', day: 17, month: 11, year: 1990 }] }, countdowns: { countdowns: [{ name: 'Urlaub', date: '2026-12-24' }] },
  profiles: { own: [{ id: 11, name: 'Küche', look: { tpl: 'planner' } }], look: { tpl: 'custom', boxes: 'v1;sb1;0,0,4,3,clock' } }
};

test('the export holds no secret and nothing of this device alone', () => {
  const e = X.buildExport(state, data, '2026-12-07');
  const text = JSON.stringify(e);
  // Review (build 97): the name (it becomes the device's .local address) and the battery size belong to
  // this device too.
  for (const k of ['wifi_ssid', 'wifi_pass', 'ics', 'bday_url', 'waste_url', 'school_url', 'pkge_key', 'adb_key', 'mqtt_ip',
    'mqtt_sn', 'mqtt_port', 'mqtt_pass', 'pin_preset', 'pins', 'ota_auto', 'ota_beta', 'device_name', 'battery_mah']) {
    assert.ok(!(k in e.settings), k + ' exported');
  }
  for (const v of ['Home', 'school.example', '192.168.1.50', '01S00A']) assert.ok(!text.includes(v), v + ' in the file');
  assert.strictEqual(e.v, 1);
  assert.strictEqual(e.kind, 'eink-dashboard');
  assert.strictEqual(e.settings.timezone, 'Europe/Berlin');
  assert.deepStrictEqual(e.settings.ics_names, ['Familie', '', '']);
  // The look travels with the profiles, not with the settings.
  for (const k of ['screen_count', 'screen_layouts', 'sleep_on', 'picture_on']) assert.ok(!(k in e.settings), k);
  assert.strictEqual(e.profiles.look.tpl, 'custom');
  assert.strictEqual(e.profiles.own[0].name, 'Küche');
  assert.ok(!('id' in e.profiles.own[0]));
  assert.strictEqual(e.countdowns[0].name, 'Urlaub');
});

test('an import becomes the right calls, the settings last', () => {
  const e = X.buildExport(state, data, '2026-12-07');
  const all = X.importSteps(e, { profiles: true, settings: true, personal: true });
  assert.deepStrictEqual(all.map((s) => s.method + ' ' + s.path), ['PUT /api/tasks', 'PUT /api/notes', 'PUT /api/birthdays',
    'PUT /api/countdowns', 'POST /api/profiles', 'POST /api/settings']);
  assert.strictEqual(all[4].body.action, 'import');
  assert.strictEqual(all[5].body.stay, true);
  assert.strictEqual(all[5].body.timezone, 'Europe/Berlin');
  const some = X.importSteps(e, { profiles: false, settings: false, personal: true });
  assert.ok(some.every((s) => s.method === 'PUT'));
  assert.strictEqual(X.importSteps({ v: 2, kind: 'eink-dashboard' }, { personal: true }), null);
  assert.strictEqual(X.importSteps({ v: 1, kind: 'something else' }, { personal: true }), null);
});
