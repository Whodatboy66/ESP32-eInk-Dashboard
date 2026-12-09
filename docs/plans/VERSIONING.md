# Release versions (short design, 2026-12-09)

## Why

The families who get a dashboard see the version on the status bar, on the update screens and in the
app. Today that is the internal build counter (".100", later ".150"), which looks like a debug number.
Releases should carry a deliberate version instead.

## Decided (by the owner)

- Classic numbers: **v1.1**, with a fix number only when there is one: **v1.1.2** (never "v1.1.0").
- Claude picks the numbers for each release (new features: the second number up, fixes only: the
  third); the owner doesn't have to.

## Approach

Considered:

1. **Version by hand in `configure.h`, the build counter stays underneath (chosen).** The displayed text
   comes from `FW_MAJOR` / `FW_MINOR` / `FW_PATCH`; `FW_BUILD` keeps ordering the updates.
2. A fix number counted up automatically per build: betas would reach the families as "v1.1.7", and a
   fix number would nearly always show. Dropped.
3. The version typed in at release time on GitHub: the firmware is built before that, and a promotion
   to stable doesn't rebuild, so the device couldn't show it. Dropped.

## Design

- `configure.h`: `FW_MAJOR`, `FW_MINOR`, `FW_PATCH` next to `FW_BUILD`; `FW_VERSION` becomes "1.1" or
  "1.1.2" (the "v" is added where it is shown, as today).
- **`FW_BUILD` stays what it is**: it only goes up, decides what a device installs, the rollback record,
  `min_build`, the release tags (`firmware-.<build>`, unchanged so older devices keep finding updates)
  and CI's "a new build on main → beta" rule. Every build still bumps it (and its `whats_new.txt` line).
- Shown: the status bar "v1.1"; devices set to the **beta channel** add the build ("v1.1 · 104") so
  test builds can be told apart (stable devices never show it). Diagnostics and the app's device page
  show version and build.
- "Update verfügbar" shows the **new** version (from the update's manifest), not the running one.
- The manifest's `"version"` field and the GitHub release name carry the new version ("v1.1 (Build
  104)"); CI reads the three numbers from `configure.h`.
- CI refuses a **stable** release (or a promotion) whose version a stable release already had.
- Until the stage 11 release the betas show **v0.9**; the first release for the families is **v1.0**.

## Constraints

- Older devices (build ≤ 100) read the new manifest as before: the `"version"` text may be longer but
  stays under the 16 characters the manifest allows; the tag format is unchanged.
- Renders: only the version text on the status bar changes (the PC renders fix the version).
- Docs: OTA_UPDATES.md (how a release is numbered), the user guides where they show a version.

## Left to the builder

The exact place of the build on beta devices if the status bar is short of room; how CI finds the
previous stable version (the latest non-pre-release's manifest or name).
