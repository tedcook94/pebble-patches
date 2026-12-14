# ⌚🥏 Pebble Patches

Patches that add Pebble smartwatch support to disc golf apps. Compatible with Morphe.

## ❓ About

| App | Status | Watchapp |
|---|---|---|
| UDisc | In development | `watchapps/udisc` (planned) |
| PDGA Live | Planned | — |

The patches connect each app to the Pebble phone app (Core "Pebble" app or microPebble) through
[PebbleKit Android 2](https://github.com/pebble-dev/PebbleKitAndroid2). Each app also needs its watchapp
installed on the watch.

### How to use these patches

Click the button below, or manually add this repo url to Morphe Manager: https://github.com/xyz-user/xyz-patches

<a href="https://morphe.software/add-source?github=xyz-user/xyz-patches">
  <img src=".github/assets/add-to-morphe.svg" alt="Add to Morphe" height="48">
</a>

## 🩹 Patches list

<!-- PATCHES_START -->

<!-- Do not modify this section by hand. The patch list is generated when release.yml creates a new release.

     This section shows one row for each app. The details of each patch are in PATCHES.md,
     which is generated at the same time. -->

#### The patch list appears here after the first release.

&nbsp;

## 🗂️ Repository layout

| Path | Contents |
|---|---|
| `patches/src/main/kotlin/app/pebblepatches/patches/<app>/` | Patches and fingerprints, one folder per app |
| `patches/src/main/kotlin/app/pebblepatches/patches/shared/` | Compatibility declarations shared by all patches |
| `extensions/<app>/` | Android code merged into the patched app, one module per app (`<app>.mpe`) |
| `watchapps/<app>/` | Pebble C watchapp for each app |
| `docs/<app>/` | Design and plan documents |
| `apks/<app>/` | Original APKs for local testing (gitignored) |

To add an app, create the matching folder in each of these places and add its `Compatibility` to `Constants.kt`.

## 🧑‍💻 Dev usage

- **Make all changes on the `dev` branch.** Merge `dev` into `main` (merge commit, no squash) for a stable release.
- Build with `./gradlew buildAndroid`. The bundle is written to `patches/build/libs/patches-*.mpp`.
- Apply it with [Morphe Desktop](https://github.com/MorpheApp/morphe-desktop), or add it in Morphe Manager as a local source.
- Use semantic commit messages: `feat:` and `fix:` create a release, `chore:` doesn't.
- Never edit generated files by hand: `patches-list.json`, `patches-bundle.json`, `PATCHES.md`, `CHANGELOG.md`.
  `release.yml` updates them.

### Before the first release

1. Create the GitHub repo `pebble-patches` and replace `OWNER` with your GitHub username in `patches/build.gradle.kts` and `.github/ISSUE_TEMPLATE/`.
2. Enable Settings > Actions > General > "Allow GitHub Actions to create and approve pull requests".
3. Optional: run `./gradlew generateSigningKey`, commit `morphe-signing.pub`, and store `morphe-signing.key`
   as the `MORPHE_SIGNING_KEY` Actions secret.
4. Optional: set up or disable the AI issue triage workflow (`.github/workflows/issue_triage.yml`). See the
   [template docs](https://github.com/MorpheApp/morphe-patches-template#-ai-issue-triage).

<!-- PATCHES_END -->

See the [Morphe documentation](https://github.com/MorpheApp/morphe-documentation) for more information.

## 📜 License

Pebble Patches are licensed under the [GNU General Public License v3.0](LICENSE), with the additional
conditions in [NOTICE](NOTICE).
