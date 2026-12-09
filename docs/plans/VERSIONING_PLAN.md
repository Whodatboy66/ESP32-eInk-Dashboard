# Release versions Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Families see "v1.1" / "v1.1.2" instead of the build counter (".150"); the build counter keeps ordering updates underneath.

**Architecture:** Three numbers in `configure.h` make the `FW_VERSION` string at compile time; one pure helper (`src/update/Version.h`) makes the text the status bar shows (with the build on beta devices). CI reads the numbers through a small tested Python helper (`tools/ota/version.py`) for the manifest's `version`, the release name and the "stable version already released" check; tags keep the build.

**Tech Stack:** C++ (Arduino ESP32, host tests with g++), plain JS (setup app), Python 3 (CI helpers, unittest), GitHub Actions.

**Spec:** [VERSIONING.md](VERSIONING.md) (approved 2026-12-09)

## Global Constraints

- Shown: `v<major>.<minor>`, plus `.<patch>` only when patch is not 0 ("v1.1", "v1.1.2", never "v1.1.0").
- `FW_BUILD` unchanged in meaning: only goes up, decides installs, rollback record, `min_build`; release tags stay `firmware-.<build>` (older devices find updates by them).
- Beta-channel devices show the build: `v0.9 · 102` (middle dot U+00B7, in `epaperFont`); stable devices never.
- Until the stage 11 release: `FW_MAJOR 0`, `FW_MINOR 9`, `FW_PATCH 0`; the first family release is v1.0.
- The manifest's `version` stays under 16 characters (`Manifest::version[16]`, `otaAvailVersion[16]`).
- German and English for every text; NVS keys never change.
- Per build: `FW_BUILD` + 1 (this is build 102), a `.github/whats_new.txt` line (≤ 70 characters per part, up to 3 parts), CHANGELOG, DEVICE_TESTS; the owner commits (no commit steps run by the executor).

## Review Focus

1. A device on build ≤ 100 reads a manifest whose `version` is "0.9": it must still offer and install it (the build decides) and show "Neue Version 0.9" without breaking — covered by a `test_manifest.cpp` case (Task 1).
2. Promoting a beta to stable after the change: the promote step must find the release by its build tag (`firmware-.102`), not by the version — Task 3's workflow edit; reviewer checks every `firmware-$VERSION` is gone.
3. The status bar with the longest text ("Update verfügbar  v1.10.12" and "v1.10.12 · 1234") next to the battery, Wi-Fi and screen dots on the narrowest status bar — the render comparison (Task 4) shows it; `shownVersion` cuts nothing (buffer 32).
4. The first stable release after the change: the previous stable release's manifest says ".63" (old style) — the check must allow it; the same version as the previous stable must be refused — `test_version.py` (Task 3).
5. Two-digit numbers ("1.10" after "1.9"): text and CI handle them as numbers, not strings — tests in Tasks 1 and 3.

---

### Task 1: The version on the device

**Files:**
- Create: `src/update/Version.h`
- Modify: `configure.h:12-21` (version block), `src/widgets/StatusBar.cpp:154-158`, `src/i18n/Strings.h` (UpdNewVersion, UpdInstalled, UpdUpdatingTo, UpdUpdatedTo, OtaUpToDate, OtaRolledBack), `src/update/OtaFlow.cpp:472` (rolled-back text arguments)
- Test: `tests/host/test_version.cpp` (new), `tests/host/test_manifest.cpp` (one case)

**Interfaces:**
- Produces: `FW_MAJOR`, `FW_MINOR`, `FW_PATCH` (configure.h, each `#ifndef`-guarded); `FW_VERSION` = "0.9" (string literal, no "v"); `namespace fwversion { void shownVersion(const char* version, uint32_t build, bool beta, char* out, size_t cap); }`

- [ ] **Step 1: Write the failing test** `tests/host/test_version.cpp`:

```cpp
// shownVersion("0.9", 102, false) -> "v0.9"; ("1.1.2", 140, false) -> "v1.1.2"
// ("0.9", 102, true) -> "v0.9 · 102"; ("1.10", 1234, true) -> "v1.10 · 1234"
// cap 6 with ("1.10.12", 9, true): no overflow, out is NUL-terminated and a prefix of the full text
```

and in `test_manifest.cpp` a case: a manifest with `"version": "0.9"`, `"build": 102` parses, `version` is "0.9", and `availability` for a device on build 101 is `Newer`.

- [ ] **Step 2: Run** `CXX=… MBEDTLS_PREFIX=… tests/host/run.sh` — Expected: test_version fails to compile (no `src/update/Version.h`); test_manifest's new case passes already (it pins old-device behaviour).

- [ ] **Step 3: Implement**
  - `src/update/Version.h`: `shownVersion` (snprintf; the beta part is `" \xC2\xB7 %u"`).
  - `configure.h`: the three numbers (0 / 9 / 0) with a comment that Claude sets them per release (features: minor, fixes: patch); `FW_VERSION` from them with `#if FW_PATCH` choosing "M.m.p" or "M.m" (`FW_STR`). Keep `FW_BUILD`'s comment: it orders updates; the shown version is the three numbers.
  - `StatusBar.cpp`: `versionBuf` from `shownVersion(FW_VERSION, FW_BUILD, otaBeta, …)`; with an update waiting: `UpdateAvailable` with `otaAvailVersion` (the new one).
  - `Strings.h`: put "v" before `%s` in UpdNewVersion, UpdInstalled, UpdUpdatingTo, UpdUpdatedTo, OtaUpToDate (de and en); OtaRolledBack without the build: "Update nach dem Neustart fehlgeschlagen: v%s bleibt" / "Update failed after the restart: v%s kept" (`OtaFlow.cpp:472` passes only `FW_VERSION`; the log line keeps the build).

- [ ] **Step 4: Run** host tests — Expected: all pass (46 files).

### Task 2: The setup app

**Files:**
- Modify: `web/app.js:1198`, `web/app.js:1207`, `web/app.js:1732`, `web/app.js:1734`, `web/dev/mock.js` (its `version` values become "0.9"), then `python3 tools/web/build.py`

- [ ] **Step 1:** The three version places show `'v' + d.version` (with `buildN` as today, so the app shows "v0.9 (Build 102)"); the update notice (`app.js:1198`) passes `v: 'v' + d.updateAvailable` ("Version v1.0 ist verfügbar").
- [ ] **Step 2: Run** `node --test tests/web/` — Expected: 32 pass; `python3 tools/web/build.py` — Expected: under the 61,440 B limit.

### Task 3: Releases on GitHub

**Files:**
- Create: `tools/ota/version.py`, `tools/ota/test_version.py`
- Modify: `.github/workflows/compile.yml` (read step lines 84-125, manifest step 333-340, release step 368-369, promote step 405-409, a test step after "Font tool tests"), `tools/ota/make_manifest.py` (help text example only)

**Interfaces:**
- Produces (`tools/ota/version.py`): `read_configure(text: str) -> dict` (keys `build`, `major`, `minor`, `patch`, ints; `ValueError` if one is missing); `version_text(major, minor, patch) -> str`; `release_name(version: str, build: int, beta: bool) -> str`; `stable_allowed(version: str, previous_stable: str | None) -> bool`; CLI `python3 tools/ota/version.py configure.h` printing `build=…`, `version=…`, `tag=firmware-.<build>` (GITHUB_OUTPUT lines), and `--previous-stable V` exiting 1 when `stable_allowed` is false.

- [ ] **Step 1: Write the failing tests** `tools/ota/test_version.py` (unittest):

```python
version_text(0, 9, 0) == "0.9"; version_text(1, 1, 2) == "1.1.2"; version_text(1, 10, 0) == "1.10"
read_configure("#define FW_BUILD            102\n#define FW_MAJOR 0\n#define FW_MINOR 9\n#define FW_PATCH 0\n") == {"build": 102, "major": 0, "minor": 9, "patch": 0}
read_configure of the real configure.h works (path from the test file)
read_configure("#define FW_BUILD 5\n") raises ValueError
release_name("1.1", 104, False) == "v1.1 (Build 104)"; release_name("1.1", 104, True) == "v1.1 (Build 104, beta)"
stable_allowed("1.0", ".63") is True; stable_allowed("1.0", None) is True; stable_allowed("1.0", "1.0") is False
stable_allowed("1.10", "1.1") is True
```

- [ ] **Step 2: Run** `python3 -m unittest discover -s tools/ota` — Expected: ImportError (no version.py).
- [ ] **Step 3: Implement** `tools/ota/version.py`, then the workflow:
  - read step: `VERSION`, `BUILD`, `TAG` from `python3 -I tools/ota/version.py configure.h`; the "already released" test keeps using `TAG` (`firmware-.<build>`).
  - for a stable release and for a promotion: the previous stable version = `version` of `manifest.json` from the latest non-pre-release (`gh release download --pattern manifest.json`; none → no check), then `version.py … --previous-stable "$PREV"`; refuse with "::error::v$VERSION was already released as stable: raise FW_MINOR or FW_PATCH".
  - manifest step: `--tag "firmware-.$BUILD"`; release step: `tag_name: firmware-.${{ …build }}`, `name:` from `release_name` (an output of the read step); promote step: `TAG="firmware-.$BUILD"`, `--title` = the stable release name.
  - new step "OTA tool tests": `python3 -m unittest discover -s tools/ota`.
- [ ] **Step 4: Run** `python3 -m unittest discover -s tools/ota` — Expected: OK; `grep -n 'firmware-\$VERSION\|firmware-\${{ needs.version.outputs.version' .github/workflows/*.yml` — Expected: no match.

### Task 4: Build 102, renders, docs

**Files:**
- Modify: `configure.h` (`FW_BUILD 102`), `.github/whats_new.txt`, `CHANGELOG.md`, `docs/DEVICE_TESTS.md` (block "Build 102: versions"), `docs/OTA_UPDATES.md` (how a release is numbered: the three numbers, the build underneath, Claude sets them), `docs/ANLEITUNG.md` / `docs/GUIDE.md` where they show a version, `/tmp/tidy/bin/cxx` (the render wrapper forces `-DFW_BUILD=91`; keep it, the version now comes from the three numbers)

- [ ] **Step 1: Run** `tools/dev/build_all.sh` — Expected: four boards rc 0, 0 own warnings, no stack frame above 4 KB.
- [ ] **Step 2: Run** the renders (`/tmp/tidy/render_all.sh "$PWD" /tmp/tidy/after102`) and compare with `/tmp/tidy/after101` per set — Expected: only the status bar's version text differs ("v.91" → "v0.9"); update-screen renders show the "v" texts; nothing else.
- [ ] **Step 3:** Docs and logs as listed; DEVICE_TESTS block: status bar "v0.9 · 102" on the beta device, the app shows "v0.9 (Build 102)", the next update shows "Neue Version v…".
- [ ] **Step 4: Run** host tests, web tests, `python3 tools/web/build.py --check`, `python3 -m unittest discover -s tools/ota` — Expected: all pass. Then one fresh reviewer over the whole change (Review Focus above).
