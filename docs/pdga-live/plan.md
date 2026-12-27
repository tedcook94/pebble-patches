# PDGA Live Pebble support: design

Target: PDGA Live `com.pdga.mobile` 1.10.1, an XAPK.

## How PDGA Live works

- A Vue 3 web app in a Capacitor shell. The scoring screens come from `@pdga-technology/digital-scorecard`.
- No Google Play services, Firebase or signature checks, so re-signing needs no MicroG. Only the
  `www.pdga.com/score` app links stop opening in the app automatically.
- Scores are kept in Vuex and local storage, and uploaded when the scorekeeper leaves a hole. Failed uploads
  are repeated with the next hole.
- It has no watch support of its own.

## Patch

| Part | Job |
|---|---|
| `capacitor.plugins.json` | Lists `PebblePatchesPlugin`, which Capacitor then loads |
| `pebble-bridge.js` (added to `index.html`) | Reads the scorecard, notes and messages; applies the watch's changes |
| `PdgaBridge` | Sends the state to the watchapp, and the watch's changes to the script |
| `RoundService` | Foreground service while a scorecard is open |
| `extensions/pebble` | PebbleKit 2 client, shared with UDisc's extension as source |

- The script calls PDGA Live's own component methods (`updateScore`, `selectHole`, `saveChangedScores`), so its
  rules apply. Minifying keeps those names, so there are no bytecode fingerprints for PDGA Live's code.
- The scoring screen only exists while it's shown. Changes from the watch wait in a queue, and the script opens
  the screen if needed.
- **Locked phone:** the foreground service isn't enough. Chromium freezes a hidden page after about a minute,
  so the plugin reports the WebView as visible during a round (`updatePageVisibility`).

## Rules for official scores

- Every change carries the scorecard's ID. The phone refuses changes for another scorecard, and the watch drops
  them when the scorecard changes.
- Every score also carries the player's ID (the lowest one of a team), never their position on the card, which
  changes when someone is removed. Unconfirmed scores follow their player; if the player left the card, the
  score is dropped with a warning.
- The watch only treats a score as saved once a scorecard from PDGA Live contains it. It resends 3 times, then
  shows "Not saved".
- A hole's scores are always sent before the hole change that uploads them.
- Full Stats players and confirmed scores can't be changed on the watch.
- The watch never submits a scorecard.

## Testing without a real event

Never test against PDGA's servers. `tools/pdga-live-mock` runs a fake server with a made-up event, and builds
PDGA Live with a throwaway patch that sends all its traffic there.

## Open

- A real round on a phone and watch.
- Prompt to install the watchapp, store listing, and building it in `watchapp.yml`.
- Score conflicts with other scorekeepers only show on the phone.
