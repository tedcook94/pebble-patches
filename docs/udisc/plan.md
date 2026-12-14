# UDisc Pebble support: plan

Target: UDisc `com.regasoftware.udisc` 24.3.10 (also declared: 24.3.4). Distributed as a split bundle:
the base APK declares `requiredSplitTypes="base__abi,base__density"`, so it can't be installed without
its ABI and density splits. Patch the full bundle (APKM/XAPK), not the base APK alone.

## Status

| # | Step | Status |
|---|---|---|
| 1 | Scaffold repo, build a test patch, check what breaks when the APK is re-signed | Done |
| 1a | `GmsCore support` patch (fixes maps after re-signing) | Done; push notifications unverified |
| 2 | Extension: `PebbleBridge` (PebbleKit Android 2, message encoding) | Not started |
| 3 | Bytecode hooks into UDisc's watch sync | Not started |
| 4 | Manifest patch (PebbleKit 2 listener service) | Not started |
| 5 | Pebble watchapp (C) | Not started |
| 6 | End-to-end test on Pebble Time and Time Round | Not started |

## Components the user installs

1. Morphe Manager (or Morphe Desktop) with this patch source, to build the patched UDisc.
2. Patched UDisc. The Play Store copy must be uninstalled first because the signatures differ.
3. Core "Pebble" app (1.0.7.7 or later) or microPebble. The old Pebble/Rebble app doesn't support PebbleKit 2.
4. The UDisc watchapp (`.pbw`), sideloaded or published to the Rebble/Core app store.
5. GmsCore (Morphe's MicroG-RE, `app.revanced.android.gms`), needed for maps. See "Re-signing" below.

## Re-signing (step 1 results, emulator, 24.3.10)

Patching re-signs UDisc with the Morphe key (cert SHA-256 `72c94903…dad4`, SHA-1 `3A:22:30:A7:…:B0:EB`).
UDisc's original certificate: `CN=Matthew Krueger, OU=Rega Software LLC`, SHA-1 `35a8427554858bef8183bdcc2a56e2061b6a9c9a`.

| Feature | Without GmsCore support | With GmsCore support |
|---|---|---|
| Email login | Works | Works |
| UDisc Pro | Recognized | Recognized |
| Maps | Blank: Play services rejects the Maps API key ("Authorization failure") | Works: MicroG-RE's MapLibre renderer, Esri satellite imagery |
| Firebase Installations (push) | `403 PERMISSION_DENIED` | No error; a real push notification not yet confirmed |
| Google sign-in | Expected to fail (untested) | Expected to work through GmsCore (untested) |
| Wear OS sync | Works | Broken: Wearable calls go to GmsCore |

**`GmsCore support` patch** (`patches/shared/gms/`, adapted from Morphe Patches, GPLv3):
- Rewrites `com.google.android.gms` and the GmsCore permissions, actions and authorities to `app.revanced.*`
  in code and manifest. The package name stays `com.regasoftware.udisc`.
- Adds MicroG's `SPOOFED_PACKAGE_NAME` / `SPOOFED_PACKAGE_SIGNATURE` metadata and package `<queries>`.
- Makes the Play services availability check return success.
- Sets Firebase Installations' `X-Android-Cert` header to the original fingerprint; Firebase computes it
  in-app, so GmsCore can't spoof it.

Maps in 24.3.10 use Google's Compose Maps library with map types NORMAL and SATELLITE, markers and
circles. No tile overlays, ground overlays or custom styles, which MicroG supports poorly.

## How UDisc's watch support works (24.3.4)

**24.3.10 changes:** Tizen support was removed (no `data/wearables/tizen` package). `WatchScorecardManagerImpl`
still has `V(Context, ScorecardMessageExt, WearMessageType, Set)` and the static Wear OS send method `W`.
Re-check the rest before writing hooks.

Obfuscated names below are specific to 24.3.4. Patches must find them with fingerprints, never by name.

- `com.udisc.android.data.wearables.sync.WatchScorecardManagerImpl` serves Wear OS, Tizen and Garmin.
  Platforms are the enum `WatchScorecardManager.WatchPlatform` (`WearOs`, `Tizen`, `Garmin`).
- **Phone → watch:** every scorecard change goes through
  `V(Context, ScorecardMessageExt, WearMessageType, Set<WatchPlatform>)`, which is
  `transferScorecardToCompanionApps` in the Kotlin metadata. It starts with the UDisc Pro check and then
  loops over the connected platforms.
  The parameter types are not obfuscated, so the fingerprint can match on them.
- **Watch → phone**, methods on the `WatchScorecardManager` interface:
  - `e(ScoreUpdate, WatchPlatform)`: `updateScore`
  - `r(HoleUpdate)`: `updateHole`
  - `d(RemoveLastThrowMessage)`, `k(ThrowTrackingScoreUpdate, WatchPlatform)`: full-stats mode only
- **Manager instance:** field `UDiscApplication.f17584e` of type `WatchScorecardManager`.
- **Message model** (`com.udisc.udiscwearlibrary`, not obfuscated):
  - `ScorecardMessage`: id, courseName, layoutName, holes, entries, startingHoleIndex, hideOverallScore,
    orderPlayersByTeeOrder, showDistancesInFeet, scoringType, throwTrackingOption
  - `Hole`: holeIndex, name, par, distanceInMeters, targetLatitude, targetLongitude
  - `Entry`: id, playerName, scores, isMainPlayer, startingScore
  - `ScoreUpdate`: entryId, holeIndex, score, pageUpdateOnly, showFinalReviewPage, randomUUID
- **Paywall:** scores sync to watches only for UDisc Pro accounts, or for the one free watch round
  (`freeWatchScorecardId`). Our hook goes after that check, so we keep the same rules.

## Hooks (step 3)

1. **Outgoing scorecard:** in `transferScorecardToCompanionApps`, after the Pro check and before the
   platform loop, call `PebbleBridge.onScorecard(ScorecardMessageExt)`. Match the method by its parameter
   types, and find the insert point with a `Set.iterator()` instruction filter.
2. **Outgoing hole change:** hook the manager's hole-change method so hole changes on the phone reach the watch.
3. **Incoming calls:** the extension can't call obfuscated methods directly. It calls static stub methods
   in the extension, and the patch rewrites each stub's body to call the real method found by its
   fingerprint (for example, the interface method with parameters `(ScoreUpdate, WatchPlatform)`).
4. **Manager lookup:** the same stub approach, reading the `UDiscApplication` field of type `WatchScorecardManager`.
5. **Round start/end:** the extension detects the scorecard changing between "no round" and "active round"
   in `onScorecard`, and opens or closes the watchapp.

Incoming score updates are passed as an existing `WatchPlatform` value, because adding an enum value
is fragile. This only affects UDisc's own analytics.

## Phone ↔ watch protocol (draft)

PebbleKit 2 messages (AppMessage dictionaries), addressed to the watchapp's UUID.
A full scorecard is small (6 players × 27 holes is under 1 KB). It fits in one message on
basalt, chalk and emery, whose maximum inbox size is about 8 KB.

**Phone → watch**

| Key | Type | Meaning |
|---|---|---|
| `MSG_TYPE` | uint8 | 1 = scorecard, 2 = hole change, 3 = no active round |
| `HOLE_COUNT` | uint8 | |
| `CURRENT_HOLE` | uint8 | index |
| `PARS` | bytes | one byte per hole |
| `DISTANCES` | bytes | uint16 per hole, in the user's units; 0 = unknown |
| `HOLE_LABELS` | cstring | `\n`-separated, only when not 1..N |
| `FLAGS` | uint8 | feet/meters, hide overall score |
| `PLAYER_NAMES` | cstring | `\n`-separated, in UDisc's display order |
| `PLAYER_SCORES` | bytes | players × holes, 0 = no score |
| `PLAYER_START` | bytes | starting score (int8) per player |

**Watch → phone**

| Key | Type | Meaning |
|---|---|---|
| `MSG_TYPE` | uint8 | 10 = set score, 11 = change hole, 12 = request scorecard, 13 = finish on phone |
| `PLAYER` | uint8 | player index; the phone maps it back to the entry id |
| `HOLE` | uint8 | hole index |
| `SCORE` | uint8 | 0 = clear |

Open question: confirm that `ScoreUpdate` with score 0 clears a score (the Garmin path ignores 0).
If it doesn't, clearing needs its own hook.

## Watch interface

Buttons: Back (left); Up, Select, Down (right).

**Hole screen:** header `Hole 7 · Par 3 · 312 ft`. One row per player: name, hole score (`–` if none),
round total relative to par (hidden if UDisc hides overall scores). Order follows UDisc. The cursor
starts on the first player without a score.

| Button | Action |
|---|---|
| Up / Down | If the player has no score: set it to par. Otherwise ±1. Going below 1 clears it to `–`. |
| Select | Next player. A player with no score stays unscored (for someone who left early). After the last player: short vibration, "Hole 7 saved" for about 1 second, then the next hole. |
| Back | Previous player. On the first player, exits the app (the round stays on the phone). |
| Hold Up / Hold Down | Previous / next hole |
| Hold Select | Menu: Go to hole…, Round summary, Finish on phone, Resend |

- A score change is sent to the phone about 1 second after the last Up/Down press, so Back or exit never loses it.
- If the phone can't be reached, the watch marks changes as unsent, retries, and vibrates once if sending fails.
- Hole changes sync both ways.
- With no active round (or no Pro access), the watch shows "Start a round in UDisc".
- **Time Round:** the current player is shown large in the center, with the previous and next players smaller.
- **Auto-open:** the watchapp opens when a round starts on the phone and closes when it ends
  (`startAppOnTheWatch` / `stopAppOnTheWatch`). Patch option, on by default.

Presses per player: par 2, bogey 3, birdie 3, skip 1.

Left out of version 1: full-stats (per-throw) scoring, and distance to the basket from phone GPS.

## Watchapp (step 5)

- C, Pebble SDK, built with the `pebble` tool (not yet installed on the dev machine).
- Targets: `basalt` (Time), `chalk` (Time Round), `emery` (Time 2), the Round 2 target (believed to be
  `gabbro`; check the SDK), and `diorite`/`flint` (black-and-white, same layout as basalt).
  `aplite` is optional because of its 24 KB of app memory.
- No PebbleKit JS. `package.json` declares `companionApp.android.apps = [{ "package": "com.regasoftware.udisc" }]`.

## Risks

1. **Re-signing:** handled by the `GmsCore support` patch (see "Re-signing" above). Still open: confirm
   a real push notification arrives, and Google sign-in for users with Google-linked accounts.
2. **Companion routing:** the Core app delivers watch → phone messages only to the first installed
   companion app listed in the watchapp (coredevices/mobileapp#255). We list only UDisc, so this only
   matters if the patched app's package name is ever changed.
3. **Permission prompt:** the Core app may ask the user once to allow UDisc. Check in step 6.
4. **App updates:** obfuscated names change with every UDisc version. Fingerprints must rely only on
   names that aren't obfuscated, parameter types and strings.

## Future: PDGA Live

When PDGA Live is added, move the PebbleKit 2 connection and message helpers out of `extensions/udisc`
into a shared extension module that both apps' extensions use.
