# Stage 9: profiles, gift mode, help (builds 94-96)

Design: [GIFT_EDITION.md](GIFT_EDITION.md), section "Stage 9". Confirmed by: DEVICE_TESTS block 11.
Order (owner, 2026-12-07: "Do the next implementation stage"): three parts, each its own build, each
device-testable on its own. Part A comes first: it is what the family uses every day.

## Global constraints

- Behaviour and looks of everything that exists stay as they are (the renders of the 222 cases stay
  pixel-identical unless a part changes that screen on purpose).
- Flash about 165 KB left of the OTA slot; RAM on the classic ESP32 tight: new tables in flash
  (`const`), no large buffers on the stack. Setup app bundle: 61,440 B gzipped limit, about 7.4 KB
  left: help texts short, no new libraries.
- Settings keys in NVS never change; new keys only. Secrets never leave the device (profiles hold no
  secrets anyway).
- German and English for every text; every new screen rendered on the PC.
- Each part: host tests first for the new logic (TDD), web tests, renders, all four builds,
  DEVICE_TESTS block, CHANGELOG, `FW_BUILD`, `whats_new.txt`.

## Part A (build 94): profiles

**What a profile is (the look):** `layout_template`, `layout_boxes`, `widget_show_mask`,
`screen_count`, `screen_layout[3]`, `screen_windows`, `screen_names[4]`, `sleep_on`, `picture_on`.
Everything else stays device-wide (WLAN, name, language, time zone, 12 / 24 h, calendar links, place,
stocks, personal data, holidays, power: clock interval, quiet hours, data intervals).

- `src/core/Profiles.h` (plain C++, tested on the PC, `tests/host/test_profiles.cpp`):
  - `struct Look` with the fields above (char arrays of the same sizes as `app.h`).
  - `uint32_t lookHash(const Look&)`: FNV over every field in a fixed order (the "(geändert)" check).
  - `bool readOwn(const char* json, OwnList&)` / `size_t writeOwn(const OwnList&, char* out, size_t cap)`:
    `/profiles.json` = `{"v":1,"own":[{"name":…,"tpl":…,"boxes":…,"show":n,"n":k,"scr":[3],"win":…,
    "names":[4],"sleep":b,"pic":b}]}`; up to `MAX_OWN = 5`, names up to 24 characters (screen font
    characters only, as the personal data). A broken file reads as no profiles.
  - Built-in profiles, a `const` table: id, name (a text key), the look:
    | id | name (DE / EN) | look |
    |---|---|---|
    | 1 | Familienplaner / Family planner | planner; screen 2 "Privat" (privacy, by a tap) |
    | 2 | Persönlicher Planer / Personal planner | personal |
    | 3 | Schreibtischuhr / Desk clock | own boxes: clock 4 × 2, weather 4 × 1, no status bar |
    | 4 | Technik / Tech | technical |
    | 5 | Klassisch / Classic | classic |
    All: every widget on, one screen unless said, sleep screen on, picture on (design: "on in the new
    ready-made profiles"). Each look must load (`layouts::loadLayoutFrom` without fallback: tested).
  - Ids: built-in 1-5, own 11-15 (the position + 11); 0 = none.
- NVS (new keys, `ConfigManager`): `prof` (uint8, the active id), `prof_sig` (uint32, `lookHash` when it
  was applied or saved). Changed = `lookHash(current) != prof_sig`.
- API (`src/web/Api.cpp`, SETUP_API.md): `GET /api/profiles` → `{"active": id or 0, "changed": bool,
  "builtin": [{"id","name"}], "own": [{"id","name"}], "max": 5}`; `POST /api/profiles` with
  `{"action": "apply"|"save"|"add"|"rename"|"delete", "id", "name"}`: apply writes the look and saves
  (restart into the same mode, like settings; the screen redraws in a few seconds); save overwrites an
  own profile with the current look; add makes a new own one (error `profiles.full` at 5, `name` too
  long / empty / characters the screen can't show); rename; delete (the active one deleted: active 0).
  Errors as `{"ok": false, "errors": {field: text}}` like settings.
- App, Start tab: a card **Profile** above the problems: one row per profile (built-in, then own), the
  active one checked, "(geändert)" after its name when changed; a tap on another row applies it (no
  confirm: one tap). Below: **Speichern** (active own and changed), **Als neues Profil speichern …**
  (name field, max 5), and for an own profile **Umbenennen** / **Löschen** (confirm). After apply: the
  "device restarts" screen as after saving.
- Factory reset erases `/profiles.json` (user data) and the NVS keys; "Neu einrichten" (part B) keeps
  them.

## Part B (build 95): gift mode ("Neu einrichten")

- App, Gerät → reset section: **Neu einrichten …** next to the factory reset: confirm, an optional
  greeting (up to 60 characters, screen font only; empty = "Willkommen!"). `POST /api/regift
  {"greeting"}`: forgets `wifi_ssid` / `wifi_pass` only, stores `gift_msg` (NVS) and `gift` = 1, then
  draws the **gift screen** and sleeps with only the button as wake (no timer).
- Gift screen (`src/widgets/GiftScreen.cpp`, rendered): the greeting large in the middle, a frame with
  a bow drawn from shapes (original, no bitmap), small "Antippen zum Starten" at the bottom.
- Next start (button, or power connected) with `gift` = 1: the **welcome screen** = the hotspot setup
  screen with the greeting as its title and three numbered steps (scan, choose your WLAN, done); the
  app in this mode shows only the WLAN step, then "Fertig". `gift` is cleared when a WLAN is saved.
  Hotspot timeout: the welcome screen stays and the board sleeps (button only), a tap starts again.
- Host test for the state rules (`gift` set / cleared, which screen a start shows).

## Part C (build 96): help, full guide, quick-start card

- App: a **"?"** in the header on every tab opens the built-in help (an overlay): the gestures, the
  status bar marks, "Was mache ich, wenn …" (no WLAN, screen doesn't change, battery low, wrong time,
  no updates, an error on the screen). German and English, a few lines each (bundle limit).
- Full guide as pages in the repo: `docs/ANLEITUNG.md` (German) and `docs/GUIDE.md` (English), for the
  family (every box, settings, updates, what to do when …), linked from the help.
- Quick-start card: Gerät → **Kurzanleitung drucken**: a print page (A6) with the device name, its
  hotspot QR code (`GET /api/qr.svg?kind=hotspot`, made by the device's QR generator), a QR code to
  the guide, the gestures, where the help is. Printed from the browser (`@media print`).

## Review focus

1. Applying a profile while several screens / a privacy screen are set: the screens, windows and the
   active screen afterwards (screenShown out of range after fewer screens).
2. A `/profiles.json` written by a newer build or broken: read as empty, never a crash.
3. Names with umlauts, quotes and characters the screen font lacks.
4. The "(geändert)" mark after saving settings unrelated to the look (it must not appear).
5. Bundle size and the classic ESP32's static RAM after each part.

## Result

### Part A (build 94, 2026-12-07)

Implemented as planned: `src/core/Profiles.h` (look, hash, file, names, built-ins; `test_profiles.cpp`
written first, 6 groups), `src/core/ProfileStore.*` (settings ↔ look, the file on the user data
partition; sizes checked against `app.h` by `static_assert`), `GET` / `POST /api/profiles`, NVS `prof`
/ `prof_sig`, the Start tab's card (the clock card's list style, no new CSS), the PC mock. Renders: 222
unchanged (no screen changed). Host tests 41 files, web tests 29. Bundle 53,961 → 55,227 B gzipped.

Rulings: the own list (about 6 KB) is allocated on the heap in the handlers (the web server runs on
the 8 KB loop stack). After "Show on the display" the app reloads the list, so "geändert" is current.
Apply saves and draws the new look without a restart (review: a restart into edit mode shows the
code screen, not the look); the app reloads its state. A built-in profile's name follows the screen
language; own names are stored as typed.

Device tests (to go into DEVICE_TESTS block 11 once the owner's edits there are saved):
- Start tab: the five ready-made profiles; a tap on one: the device restarts into the app, the screen
  shows that look (Familienplaner: tap → the privacy screen; Schreibtischuhr: large clock, no status
  bar)
- Change something on the Screen tab and show it: "geändert" after the profile's name
- Als neues Profil speichern … "Küche": listed, active; change the look, **Speichern**: "geändert" gone
- Umbenennen, Löschen (also the active one: none is checked afterwards); a 6th own profile: refused
- A name with an emoji: refused with the message under the list
- Settings saved on the Data tab (e.g. a calendar name): no "geändert"

### Part B (build 95, 2026-12-07)

Implemented as planned: `src/core/GiftMode.h` (greeting, start screen, end; `test_gift_mode.cpp`
written first), `src/widgets/GiftScreen.*` (frame and bow from shapes, the greeting wrapped to three
lines in the new font `Greeting_36`: the text font's 111 characters at 36 px, 7.9 KB; the existing
large fonts lack "!" and ","), the welcome screen = the hotspot screen with the greeting as its title,
a third step and "tap to start again", `POST /api/regift`, `device.gift`, the gift's hotspot timeout
(sleep, button only), the Device tab's section, the guide's WLAN-only path, the PC mock. Renders: 228
(the 222 unchanged, 3 new screens per language). Host tests 42 files.

Rulings: the gift screen and the hotspot timeout sleep through App.cpp's `sleepNow` (exported as
`sleepUntilButton`). A plain first start keeps its hotspot on as before (only a gift sleeps after the
timeout); the welcome title is cut with "…" when longer than the space left of the QR code (the full
greeting is on the gift screen). The gift's guide doesn't send the layout (the device keeps its look).

Device tests (for DEVICE_TESTS block 11):
- Device tab → Neu einrichten, greeting "Frohe Weihnachten!": the app says the gift screen is shown;
  the display: frame, bow, the greeting, "Antippen zum Starten"; the device sleeps (no clock wakes)
- Battery off and on again (or a tap): the welcome screen with the greeting, the QR code, three steps;
  the app opens with only the Wi-Fi step; save: the dashboard with every setting as before
- Leave the welcome screen alone for 5 minutes: it stays, the device sleeps; a tap brings the hotspot
- Empty greeting: "Willkommen!"; an emoji: refused at the field

### Part C (build 96, 2026-12-07)

Implemented as planned: the help (a "?" in the header of every tab; the help replaces the tab's content
until closed or another tab is chosen), `docs/ANLEITUNG.md` / `docs/GUIDE.md`, the quick-start card
(Device tab; an A6 print view, `@media print` prints only the card), `GET /api/qr.svg` with
`src/ui/QrSvg.h` (`test_qr_svg.cpp`: the path covers exactly the QR library's dark modules; checked
against a broken writer, it fails), `device.repo`. `tests/host/run.sh` links `qrcodegen.c` for a test
with `// needs: qrcodegen`. Renders: unchanged against part B (the hotspot screen's QR text moved into
`hotspotQrText`). Bundle 55,981 → 58,023 B gzipped (3.4 KB left of the limit).

Rulings: the help is part of the app (no request), the full guide is a repo page (a link; costs nothing
on the device). In the PC mock the card's QR images stay empty (images bypass the mock's `fetch`).

### Stage review (a fresh agent, 2026-12-07) and the fixes (build 96)

Fixed: (1) the gift's guide forced German (the first-start rule) and sent the language: now a gift
keeps its language; (2) a factory reset left `/profiles.json`: erased now; (3) applying a profile in
edit mode restarted into the code screen instead of showing the look: saves and draws without a
restart, the app reloads; (4) without a button pin nothing could wake the gift: `/api/regift` refuses
(`ErrGiftNoButton`), the gift's hotspot stays on without a button; (5) a stored list that couldn't be
read (memory, a newer build's file) could be overwritten by "add": refused now; (6) "Neu einrichten"
left the Wi-Fi driver's copy of the network: `esp_wifi_restore()` as the factory reset does; (7) the
gift's single step tests the Wi-Fi before saving ("go on" saves anyway); (8) `/api/qr.svg` sent a
String copy of up to 20 KB: sent with its length; (9) the gift ends only with name and password saved;
(10) the profile card: buttons off while busy, save / save as new off with unsaved edits (a note says
why), the active profile tapped again while "geändert" brings back its saved look, a confirmation only
with unsaved edits; (11) the guide QR follows the app's language, the tabs aren't marked selected while
the help or the card shows, a duplicated comment. Kept: the 404 text of `/api/qr.svg` in English (the
app never shows it). After the fixes: host tests 43, web tests 29, renders unchanged, the four builds.

**Sizes after the stage** (build_all.sh, build 93 → 96): esp32 1,786,320 → 1,819,600 B (92.5 % of the slot),
RAM 118,608 → 119,408; C6 1,801,136 → 1,836,384 B (93.4 %), RAM 112,956 → 113,748; RTC unchanged; no
warnings. Setup app 55,227 (A) → 58,389 B gzipped (B and C; 3.0 KB left of the limit).

