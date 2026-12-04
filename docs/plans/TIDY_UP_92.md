# Tidy-up (build 92): bloat out, behaviour and look 1:1

Asked for on 2026-12-04: "Tidy up the repo again … Make sure to check for any blobs of code,
restructuring, old bloat … ENSURE THAT FUNCTIONALITY, VISUALS, … REMAIN 1to1 TO BEFORE. ALL THAT IS TO
CHANGE IS REMOVING OLD BLOAT, TRASH, ETC."

**Process (owner):** a full analysis (five parallel read-only audits: core, services, widgets / UI, web
app / API, repo / docs / tools), this plan, a double check of every item against the code (corrections
marked *DC*), a review of the plan by a different agent (marked *R*), the implementation, a finishing
pass.

**Base:** build 91 (committed by the owner before this starts).

## How "1:1" is proven

1. **Baseline before any change** (build 91 tree): every PC render case (`tools/render/render.sh`, all
   cases, German and English, with the sample picture) into `/tmp/tidy-before`; host tests, web tests,
   tool tests; the four firmware builds' sizes.
2. **After:** the same renders into `/tmp/tidy-after`, compared pixel by pixel: **0 differing pixels**
   for every case (the version text excepted, which is the same 91 → 92 change everywhere: renders are
   made with the version forced to the same value for the comparison).
3. All tests green (tests change only where they asserted removed dead data; each such change listed).
4. All four profiles build with no warnings; flash and RAM may only go down.
5. Fonts: after removing glyphs, every kept glyph's bitmap bytes are identical (checked by a script
   that compares the generated headers glyph by glyph).

## What is NOT done (would change behaviour or looks — owner decisions, listed in the result)

- The app's "old data" flag in Diagnostics uses the widget table's fixed intervals, the screen's badge
  uses the data intervals (`Api.cpp` services vs `Dashboard.cpp drawStaleMark`): they can disagree.
- Classic's weather row and the sleep screen print "-0°" for a temperature just below 0 (the grid
  designs don't).
- `device.usb` in `/api/state` is always `false` (`usbPowered()` exists).
- The compact printer box keeps a 60 / 80 px row height for its one-line spool cells (rows sit far
  apart with 2 AMS in a tall compact box).
- The agenda's times are always 24-hour (comment in Widgets.h says otherwise: the comment is fixed, not
  the behaviour).

## Items

Status: **do** · **keep** (looks like bloat, must stay) · **ask** (above).

### T1 Images and the render tool
- **do** Keep the 7 pictures shown in README / USER_GUIDE (`planner`, `personal`, `classic`, `minimal`,
  `technical`, `custom-top-agenda`, `custom-no-status-bar`) plus 3 showcases for the new features
  (`weather-full`, `printer-2x2`, `privacy-picture`); delete the other 41 PNGs.
- **do** `render.sh`: all cases still render (the regression check), by default into `/tmp/eink-render`;
  `--docs` writes only the docs set into `docs/images/layouts/`. Usage comments in render.sh / render.cpp.
- **do** Links: USER_GUIDE's "(example)" links to deleted pictures → removed or pointed at a kept one;
  DEVICE_TESTS links to renders → "render with `tools/render/render.sh`"; ADD_A_WIDGET.md note.

### T2 Fonts (flash only, the screen unchanged)
- **do** MDI_80_Sparse: only the 8 weather icons `svc::weatherIcon` returns (22 glyphs removed, ~13 KB).
- **do** MDI_22_Sparse: remove the 30 code points nothing draws (F0085 F00F5 F018B F0210 F032C F032E
  F04CF F054E F0568 F05A9 F05AA F05B8 F06A5 F06A6 F06BD F0717 F08BC-F08BF F0D41 F0D43 F0E1E F1192 F1294
  F1295 F1299 F1446 F1797 F1B9A). *DC:* F007B-F0082 look unused to a grep but are the battery levels
  reached as `MDI_BATTERY_10 + n` (StatusBar.cpp): **keep**.
- **do** WxValue_44: drop `. , :` (never drawn).
- **do** Icons.h: remove `MDI_FAN_*` (3), `MDI_SPOOL`, `MDI_POWER_ON/OFF` (no users).

### T3 Dead code and data
- **do** `src/web/SetupServer.cpp readPinField` (no caller, `/basic` leftover).
- **do** `screen_tap`: not read since build 90 — out of app.h, ConfigManager (load / save; the orphan
  NVS key on devices is harmless), Api (state, settings), render.cpp, SETUP_API.md. (`ErrScreens` text: **ask**, R 8.)
- **do** Printer fan speeds (`cooling_fan_speed`, `big_fan*`, `fanPercent`) and the stocks' 52-week
  high / low: parsed, stored in RTC, never drawn — out of struct, parser, Yahoo filter, render sample,
  the test lines that asserted them (RTC −~50 B).
- **do** `MakerWorld::lastUpdated` (set, never read).
- **do** `LayoutItem`: `Active` (always true), `ColWidth` (only weather Classic reads 100: a constant),
  `RowHeight` (every reader gets 22: one `LINE_H`), `Option` (only the printer name: read
  `printer_name` directly; the clock's zone branch is dead). `Refresh` **keep** (status bar 60, printer 4
  and the API's stale flag use it); comments say what it is now.
- **do** `daysInMonth` global (MonthView), `loadDefaultLayout` (render tool → `loadLayout`),
  `findLayoutIndexByID` → file-local, `power::CLOCK_CHOICE_COUNT`, `DBGV`, `DBG_SEP`,
  `Plan::nightMinutesLeft` (only a test read it), `setProblem(PROBLEM_PRINTER, false)` (nothing sets it;
  the bit stays), unused includes (each confirmed by a build: App.cpp `PinMapping.h`, Api.cpp duplicate
  `<new>`, SetupServer.cpp `/basic` leftovers), `fetchWeatherDirect(item)` / `fetchBambu(item)`
  parameters, strings `WxRainChance`, `PrinterDone`, `PrinterEmpty` (+ their test lines).
- **do** web: `saved('x') !== undefined` guards for "older firmware" (the app always comes with its own
  firmware), the object-shaped `layoutFallback` branch, layout.js's English `text` per error (the app
  shows `vText(code)`; the test switches to `code`), app.css duplicates.
- **keep** The `"sleep"` → privacy alias (build-89 settings on devices), `plainOnly`, `previous`,
  `MonthMarks`, `readLinesOnce` trampoline, `MinizNames.h` / `Inflate.c`, `Gunzip::packedBytes`,
  NVS key names, PROBLEM bit order, OTA test blocks, the classic ESP32 boot delay, render stubs.

### T4 Duplication (one place each, same results)
- **do** `1700000000` (≈30 places) → one `REAL_TIME` constant (each site's `<`, `<=`, `>` kept).
- **do** Minute-of-day from a time (6×) → one helper.
- **do** App.cpp "everything fresh" (`fullRefresh / forceFetch / bootCount = 0`, 6×) → one helper;
  the calendar's hand-copied `serviceDue` → `serviceDue()` from WakePlan.h; the whole-screen draw loop
  (critical, sleep) → one helper; `recordFetch` / `turnedStale` folded into `afterFetch`.
- **do** Interval defaults written 3× and their NVS keys by hand → one table.
- **do** The bounded sorted insert (4×: agenda, mergeAgenda, parcels, school holidays) → one template
  (each keeps its comparison, so ties keep their order).
- **do** Log host extraction (2×), time-zone setup (2×), battery-percent-for-the-app (2×), the "always
  shown" widget mask (3×), weekday-in-n-days (2×), tm from a date (3×), the black badge (2×), luminance
  (2×), printer name (2×), text-width wrappers → one helper each.
- **do** Api `handleSettings` (~330 lines): the 9 bool fields as a table, the two "array of names"
  loops as one helper, indexed error keys one way.
- **do** OtaFlow.cpp: forward declarations nothing needs, misplaced comments.

### T5 Long functions (pure moves, same order of side effects)
- **do** `appSetup` (~650 lines) → static phases in App.cpp: setup requests, screen choice, power,
  night / critical wake, wake inputs, downloads, drawing, next sleep. Only moves: the statements stay in
  order; locals become parameters or a small `Wake` struct.
- **do** `drawStatus` (~120 lines) → left part, dots, right icons; `bambuWidget`, `gCalWidget`,
  `runUpdateSession` → a few helpers each.
- **do** `drawFittedString` → `src/ui` (used by 10 files that include Personal.h only for it).

### T6 Comments and docs
- **do** Comments describing old behaviour or build-83..86 debugging (HttpBody, Calendar, Inflate,
  ServiceData RTC note, WakePlan "extracted unchanged", bootCount 3 descriptions, Registry, Clock,
  StatusBar, SleepScreen, WeatherLayout, PrinterLayout, SparseFontBase, app.h screens).
- **do** README (repo layout: `web/i18n.js`, `tools/feeds`, `tools/picture`; credits fine),
  USER_GUIDE (refresh table per data type, button table with screens / night tap, constants renamed,
  "measurements will replace" sentence, fork wording, FW_BUILD example, screens bar), PROJECT_INFO
  (fork wording, tests incl. Python tools and renders, data feeds + picture workflow, empty "Open
  points"), CHANGELOG header, sketch.yaml "planned OTA slot", IMPLEMENTATION_PLAN (where we are,
  stage 8 boxes ticked, "2 / 5 / 10 min", USB meter note, /basic duplicate), DEVICE_TESTS (the orphan
  stage-8 checklist with "2 / 5 / 10 min", POWER.md mentions). docs/plans/* stay as history.
- **keep** Duplicated quick-start / hardware text between README and USER_GUIDE is reduced to links,
  not deleted.

## Review corrections (R, a separate agent, 2026-12-04) — binding for the implementation

1. Printer name: the fallback stays **"Bambu"** (Registry.cpp stores it; `tr(WPrinter)` in Printer.cpp
   is the dead part). A render case with an empty printer name in both before / after.
2. "Everything fresh" is two things: 4 sites set `fullRefresh + forceFetch + bootCount=0` (button,
   layout change, critical over, morning), 2 only `fullRefresh + bootCount=0` (redrawAll, after the
   update screen); the screen tap clears `forceFetch` again. Two helpers; the "(and refetch)" comment
   is wrong and fixed.
3. Calendar `serviceDue`: called with `onLayout = true` (a dropped school list can force `calendarIf`
   without a month or agenda box).
4. appSetup split: setup / hotspot / edit-mode returns still end the wake; `pictureBuf` lives until the
   draw and is allocated at the same place; `problemsAtStart`, `wakeMsg`, `otaTodayKey`, `wake`,
   `schoolUrl`, `todayNum` carried by reference (8 KB loop stack); `historyStepMin` before the critical
   sleep; the bootCount rounding before the critical / morning resets; `OTA_TEST_CRASH` / `_HANG` stay.
5. REAL_TIME: merge `datastore::REAL_TIME` and `SERVICE_REAL_TIME` into one PC-compiled constant;
   every `<` / `<=` / `>` kept.
6. Sorted insert: 5 sites (+ MonthModel.h highlights); takes a built element; dedup / filters stay
   before it; strict "move while existing goes after", never `>=`.
7. handleSettings: error keys exactly as now (`ics.N`, `screen_layouts.1-3` 1-based, `screen_names.N`,
   `ics_names.N`, `ics_every.N`), validation order kept; bool keys ≠ variable names.
8. `ErrScreens` text: the app shows it → **ask**, not changed.
9. Interval table in the Service order; WakePlan.h's and render.cpp's copies too.
10. layout.js `text`: web/dev/mock.js reads `errors[0].text` → the mock uses the code too.
11. Web guards: app.js's `lang !== 'de'` first-run rule kept; the `=== undefined` form too.
12. app.css: only `.task input[type=text]` / `[type=date]` are real duplicates.
13. The shared 22 px line constant gets its own name (`month::LINE_H` is 20 px).
14. drawStatus split: one `batteryForDisplay()` read; `problemsShown` / `powerNoteShown` every call.
15. RTC shrink moves `.rtc_noinit`: on the restart 91 → 92 a kept edit session and the quiet battery
    reading are lost once (harmless, in the CHANGELOG).
- Missed, added: `setupHostName()` (no caller); `holidays::stateCode/stateName` **keep** (tested
  helpers); App.cpp misplaced comments; Api.cpp "time or 0" twice.

### Verification, extended

- **Frozen build-91 tree** in `/tmp/tidy/base91`; both sides rendered by the same harness with the
  version forced (a compiler wrapper adds `-DFW_BUILD=91`); German and English with `screens`, a fixed
  picture and the stripes fallback, an empty printer name; the baseline rendered twice.
- **Fonts:** every kept glyph's record and bitmap compared by a script; a new host test that every
  Icons.h constant in use, `MDI_BATTERY_10..+8` and every `weatherIcon()` result exist
  (`tests/host/test_icon_coverage.cpp`).
- **Code the renders don't reach** (App, Api, ConfigManager, services, OtaFlow, SetupServer): only pure
  moves / mechanical dedups, re-read against the base; builds also with `-DDEBUG=0` and the two OTA test
  flags; `tools/web/build.py --check`; RTC under 6,000 B; a device smoke block in DEVICE_TESTS.
- **Web app:** no browser here: only mechanical guard removals and two CSS merges; covered by the device
  smoke block.

## Result

**Proof of 1:1** (2026-12-04): the build-91 tree frozen in `/tmp/tidy/base91`, both sides rendered by the
same harness with `FW_BUILD` forced to 91: 222 images (German and English with the setup / update /
charge screens, the picture of the day and its stripes fallback, an empty printer name), the baseline
twice (identical), after every step of T2-T5: **0 differing pixels in all 222**. Fonts: every kept glyph's
record and bitmap identical (script), the removed ones exactly the planned 30 + 22 + 2. Host tests 40 files
(39 + the new `test_icon_coverage.cpp`, which fails when a drawn icon is missing), web tests 29, tool tests
(feeds, picture, fonts), `tools/web/build.py --check`, actionlint: all pass. App.cpp: a line-by-line
comparison of old and new code lines (only the planned differences). A finishing review by a fresh agent.

**Sizes** (build_all.sh):

| profile | app 91 → 92 (bytes) | RAM 91 → 92 | RTC 91 → 92 |
|---|---|---|---|
| esp32 | 1,803,984 → 1,786,176 (−17,808) | 119,704 → 118,608 | 4,868 → 4,804 |
| esp32_waveshare | 1,803,984 → 1,786,192 | 119,712 → 118,616 | 4,868 → 4,804 |
| esp32c6_firebeetle | 1,818,320 → 1,801,024 (−17,296) | 114,044 → 112,956 | 4,768 → 4,704 |
| esp32c6_supermini | 1,818,352 → 1,801,072 | 114,052 → 112,964 | 4,768 → 4,704 |

No warnings in any profile; also built: `-DDEBUG=0`, `-DOTA_TEST_CRASH`, `-DOTA_TEST_HANG` (C6). Setup app
bundle 54,250 → 53,961 B gzipped.

**Finishing review** (a fresh agent, statement by statement against the frozen 91): no behaviour change
found. Its leftovers, all fixed: ADD_A_WIDGET.md still named RowHeight / the two table columns; a
DEVICE_TESTS link to deleted renders; Fetchers.h described the removed weather parameter; "tm from a
date" (3×) → `i18n::dateTm`; the two text-width wrappers → `textWidth` (TextFit.h); the 22 px line
twice → `LIST_LINE_H` (Widgets.h); the badge's needless width; `privacy-picture.png` not linked (now in
the user guide). Declined: making `appTime` / `appBatteryPercent` static (they are already in Api.cpp's
anonymous namespace). Renders (222, 0 px), host tests and the four builds rerun after these fixes.

**Done:** T1-T4 and T6 as planned (with R 1-15); T5: `appSetup` → 12 steps sharing a `Wake` struct
(`appSetup` itself 20 lines), `drawStatus` → date / screen dots / right icons, `bambuWidget` → head /
progress / temperatures, `drawFittedString` and the black text box → `src/widgets/TextFit.*`.

**Rulings** (decided while implementing; cost if wrong in brackets):
- App.cpp keeps `PinMapping.h`: it uses `activePins` (the audit was wrong). [none]
- `drawFittedString` went to `src/widgets/TextFit.*`, not `src/ui`: it uses personal's UTF-8 step, and
  ui must not depend on personal. [a move later]
- The two "host for the log" helpers (HttpJson.cpp, Calendar.cpp) stay: they stop at different
  characters (`/?` vs `/`); one helper would need a parameter to save one line. [none]
- Comments that give the reason for a value (Inflate.c, HttpBody.h, Calendar.cpp timeouts, the plain
  fallback) stay, though they name builds 83-86: they are the "why", not old behaviour. [none]
- `gCalWidget`, `runUpdateSession` (about 75 / 90 lines) and `handleSettings` / `handleState` stay one
  function each: one drawing or one check per field in a fixed order (the error keys follow it);
  splitting would only pass a dozen values around. [readability only]
- The doc pictures kept: the 7 the docs show + 3 of the new features; DEVICE_TESTS links to renders
  point at `render.sh`. [a picture re-rendered with `--docs` if wanted]
- Outside the items: the workflows `feeds.yml` / `picture.yml` moved to `actions/checkout@v7` and
  `setup-python@v7` (Node 20 deprecated; both versions exist and run on Node 24). [none]
- The new update-screen line for 92 is one line ("Aufgeräumt: …"): nothing else changes for the user.

**Owner questions** (unchanged, see "What is NOT done" above, plus R 8): the app's "old data" flag vs
the badge's intervals; "-0°" in Classic and on the sleep screen (DEVICE_TESTS' build-91 line expects
none); `device.usb` always false; the compact printer row height; agenda times always 24 h; the text of
`ErrScreens`; the app's privacy-screen text still says "(later: the picture of the day)"
(`web/i18n.js` `privacyExpl`, shown in the app, so not changed here).
