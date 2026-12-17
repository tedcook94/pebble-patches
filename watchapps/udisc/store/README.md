# Store listing assets

Used when publishing to the Pebble app store. Screenshots are named `<platform>_<n>.png`, which
`pebble publish` uses to file them under each watch model.

| File | Shows |
|---|---|
| `screenshots/<platform>_1.png` | Scoring a hole mid-round |
| `screenshots/<platform>_2.png` | Round summary |
| `screenshots/<platform>_3.png` | Finish screen after the last hole |
| `icon_small.png` (80×80), `icon_large.png` (144×144) | Store icons, from UDisc's app icon |

Screenshots use made-up players. They were captured from the SDK emulators with a script that
plays the phone side of the protocol.

Publish (from `watchapps/udisc`, after `pebble login`):

```sh
pebble publish --pbw build/udisc.pbw --name "Scorecard for UDisc" \
  --description "$(cat store/description.txt)" --category tools \
  --icon-small store/icon_small.png --icon-large store/icon_large.png \
  --source https://github.com/tedcook94/pebble-patches \
  --screenshots store/screenshots/*.png --release-notes "<notes>"
```

Add `--is-published` to make the release visible immediately.

`pebble publish` only sends the category, icons (`--icon-small`, `--icon-large`) and name when it
creates the app. For an existing app it uploads just the `.pbw`, screenshots and release notes:
change the category and icons in the developer dashboard (Edit Listing) instead.
Without icons, the store generates one when the app is created.

The store shows "Android + iOS" for every watchapp; the description states that only Android works.
