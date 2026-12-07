# Stage 10: complete the features (build 97)

Regrouped on 2026-12-07 ([IMPLEMENTATION_PLAN.md](../IMPLEMENTATION_PLAN.md), stage 10): every feature
still to build, each topic finished in one place, in an order where nothing built later reworks
something before it. Then one thorough device test (stage 11). Design background:
[GIFT_EDITION.md](GIFT_EDITION.md) ("Stage 10"). Confirmed by: DEVICE_TESTS block 12.

## Global constraints

- Everything that exists keeps its behaviour and looks unless a step changes it on purpose (the PC
  renders of the existing cases stay pixel-identical otherwise).
- Flash: about 120 KB left in the OTA slot; the classic ESP32's static RAM is tight: tables `const`,
  no big buffers on the stack (the web server runs on the 8 KB loop task).
- The setup app: the main bundle stays under 61,440 B gzipped; the on-demand part (step 0) under 24 KB.
- Secrets never leave the device: WLAN password, calendar / birthday / waste links, API keys, MQTT
  password (not in an export, not in the log, `secretLink` style in `/api/state`).
- NVS keys never change; new keys only. German and English for every text.
- Each step: tests first for new logic (host / web), renders, all four builds; per build `FW_BUILD`,
  `whats_new.txt`, CHANGELOG; one stage review at the end.

## Step 0 (build 97): room in the setup app

- `web/extra.js`: the rarely used parts as a second file, loaded on demand: the help view, the
  quick-start card, Diagnostics (and, from step D, export / import), with their texts (added to
  `I18N.dict` when it loads). `tools/web/build.py` bundles it separately (`WEB_EXTRA_GZ`, limit 24 KB,
  `--check` covers both); the firmware serves it at `GET /extra.js` (gzipped, no session needed: it is
  code, like `/`). `web/dev/index.html` points the app at `../extra.js`.
- The app: `extraPart(name)` draws a part when the file is there, else loads it once and shows
  "Lade…"; a failure shows the error with a retry.
- The main bundle shrinks by the moved code and texts; everything looks and works as before.

## Step A (build 98): power, finished

- The cost model (`power::CostModel` in `PowerPlan.h`) fitted to the measurement of DEVICE_TESTS
  block 8 (0.8 % per day ≈ 131 days, every minute, no quiet hours, 3000 mAh): the estimate for every
  minute without quiet hours ≈ 131 days, the other choices by the model's shape. The measured factor
  stays (clamp 0.1-10) and is then close to 1.
- The measured stretch remembers whether the quiet hours were on (a column in the battery history;
  old lines read as "unknown" = the current setting); the calibration compares like with like.
- Host tests: the model's numbers, the history line with and without the new column.

## Step B (build 98): consistency fixes

- No "-0°" in Classic's weather row and on the sleep screen (`wxlayout::tempText` everywhere); the
  renders change only where a temperature just below zero is drawn (a new render case).
- The app's "old data" flag (Diagnostics) from the per-data intervals (`data_interval`), as the badge.
- `device.usb` from `usbPowered()`.
- The privacy-screen text in the app without "(später: das Bild des Tages)".

## Step C (build 99): new boxes

- **Waste box** (`waste`): a link field "Abfuhrkalender" (Data tab; secret like the calendar links),
  read once a day like the birthday link (FeedSchedule, 6 h after a failure). abfall.io links: a
  `timeperiod=YYYYMMDD-YYYYMMDD` part is replaced with today until a year from today on every
  download. The next pickups (date, kind) kept in RTC; the box shows them with an icon per kind
  recognised from the title (Rest(müll|abfall), Bio(tonne|abfall), (Alt)papier / Blaue Tonne, Gelbe
  Tonne / Gelber Sack / Wertstoff(e), Glas; others a plain bin); from 18:00 the day before, the status
  bar says "Morgen: Gelbe Tonne". Sizes like the other list boxes (2 × 1 and up).
- **Countdown box** (`countdown`): up to 3 entries (name, date) on the Data tab, stored with the
  personal data (`/countdowns.json`); "Noch 12 Tage bis Urlaub", on the day "Heute: Urlaub!", gone the
  day after.
- Both in the layout editor's widget list and the layouts' rules. The ready-made profiles stay as they
  are (the boxes are placed in the layout editor; the renders of the existing cases stay unchanged).
- Host tests: the period rewrite, the title → kind rule, the "tomorrow" note, the countdown texts and
  the date rules; render cases for both boxes in each size.

## Step D (build 100): export / import

- Export: `GET /api/export` → `dashboard-<name>-<date>.json` (`{"v":1, "device":{…}, "profiles":[…],
  "active":…, "settings":{…}, "tasks":…, "note":…, "birthdays":…, "countdowns":…}`), **no secrets**.
- Import: the app reads the file, shows what it holds, the user chooses parts (profiles / settings /
  personal data), `POST /api/import` applies them; the target keeps its WLAN, links and keys.
- In `web/extra.js` (Gerät tab → "Sichern und übertragen"). Host tests: export has no secret field;
  import of each part; a file of another version is refused.

## Step E (with the last build): docs follow

The help (extra.js), `docs/ANLEITUNG.md` / `docs/GUIDE.md`, the user guide, SETUP_API, DEVICE_TESTS
block 12.

## Review focus

1. Loading `/extra.js` in the hotspot (no internet) and in edit mode (session) on a slow phone.
2. The waste link from abfall.io over a year change; a link with no `timeperiod`; an empty answer.
3. Export of a device with every secret set: none in the file; import into a device with other
   secrets: kept.
4. The classic ESP32's static RAM after the new RTC data (pickups) and boxes.
5. Old battery history lines without the quiet-hours column.

## Result (build 97, 2026-12-07)

All steps in one build (nothing was released in between). Tests: host 45 files (new: `test_waste.cpp`,
`test_countdowns.cpp`; extended: profiles, power plan, battery rate, weather layout), web 32 (new
`tests/web/extra.test.cjs`; the i18n test covers `extra.js`). Renders: 240, the existing ones unchanged
except the intended "0°" in Classic and on the sleep screen; new `waste-countdown`, `waste-large`,
`waste-evening`. Bundles: main 58,389 → 53,758 B, `extra.js` 9,835 B (gzipped). All four boards build
without warnings; the classic ESP32's sleep memory 4,804 → 5,100 of 6,000 B.

- **Step 0:** help, quick-start card, Diagnostics (and the new back-up view) moved to `web/extra.js`
  with their 65 texts, loaded on demand (`GET /extra.js`); a broken or failed load shows an error with a
  retry.
- **Step A:** `CostModel` fitted to the measurement (131 days every minute; the old guesses scaled evenly:
  about 1 s at 35 mA per wake, 3.5 s of Wi-Fi an hour, 13 µA asleep) plus 3 % a month self-discharge;
  the battery history's fifth column (quiet minutes), a change ends the stretch.
- **Step B:** `maxMinText` (no "-0°", %.0f's rounding kept); Diagnostics' "old" from `data_interval`;
  `device.usb`; the privacy text.
- **Step C:** waste box and countdown box as planned; the status bar's "· Morgen: …" redraws at 18:00 by
  its hash like the power note; bin icons from MDI (checked by `test_icon_coverage.cpp`).
- **Step D:** export in the app (`buildExport`: no secrets, nothing of this device alone, the look with
  the profiles), import as the existing calls plus `POST /api/profiles` `import` (every look checked by
  `validLook`, which also checks the boxes' geometry).

Rulings: one build number for the stage; the ready-made profiles keep their looks (the new boxes are
placed in the editor); the waste link is read even without its box (the status bar note); the link
check moves the abfall.io period only for the waste link (calendar links are read as they are).

Stage review (fresh agent) and fixes: the export carried the device name (its `.local` address) and the
battery size: both stay now; the measured battery use read the oldest 200 history lines: now all, the
newest kept; the link check's extra buffer and the waste download's URL off the stack; the loader treats
a broken `extra.js` as an error (no reload loop), keeps what waited for it, shows "Lade…" when Diagnostics
opens; today's countdown is shortened to its box, text buffers can't cut a character; the waste box says
"no pickups" when every kept one is over; the app's layout sketch draws the two boxes, the printer-merge
list has them; the import says it replaces the own profiles, can't run with no part chosen, the same file
can be chosen again; the export's requests run one after another; doc slips.
