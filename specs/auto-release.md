# Automatic releases for every platform

**Goal (the user, 2026-12-29, urgent):** the downloads on `sfn101/TrackWerk` hold a build for every platform we support, and every push to `main` rebuilds and replaces them.

## How it works

- **GitHub Actions builds them** *(default)*: clean machines, the exact public commit, no dependence on one PC. New workflow `.github/workflows/release-latest.yml`.
- **Trigger:** push to `main`, or by hand (`workflow_dispatch`). A run by hand on another branch builds everything and publishes nothing.
- **All or nothing:** the publish job needs the checks of `build.yml` and every package job. One failure: the previous downloads stay as they are.
- **One rolling pre-release** *(default)*: tag `latest-build`, titled "TrackWerk DX, latest build", moved to the commit it was built from, its files replaced. Hand-tested versions stay separate releases with their own tag (`v…`) and are never touched.
- **A newer push cancels an older run** (`concurrency`), except while it is publishing.
- **Rights:** `contents: write` on the publish job only. Nothing is sent upstream.
- **The page says:** automatic build, commit, date, not hand-tested, which file is for which device, and that songs are `.twx` and older `.ptp` songs don't open.

## Files

| File | Built by |
|---|---|
| Windows x64 zip | `shell/build-windows.ps1` |
| Android APK | Gradle `assembleRelease` |
| Linux x64 tar.gz, x64 and arm64 .deb | `shell/build-linux.sh`, `release-tools/1.2/linux/make-deb.py` |
| PortMaster (aarch64) | `shell/build-portmaster.sh` in its Docker image |
| TrimUI Brick, RGB20S, Anbernic H700, R36S, R36 Ultra | the aarch64 handheld program with each device's launcher from `shell/<device>/` |
| Miyoo Mini (offline) and Mini Plus | `shell/build-miyoo.sh`, once per profile |
| SHA256SUMS.txt | publish job |

- Names carry version and short commit. The large sample pack and manuals stay separate downloads *(default)*: they don't change with each push.
- The Lab is a Windows test bench and isn't published.
- Downloaded toolchains and SDKs are pinned by version and checked by SHA-256.

## Sounds kept outside git

Found 2026-12-29: `mellotron-tapes.bin` (7.8 MB), `d500-data.bin` (12.7 MB) and the built-in sound banks (GeneralUser-GS, MS_Basic, FF14) reach `Documents/TrackWerk/Sounds/Built-in` only through `synthlab/sounds/install-sounds.ps1` on the developer's PC. A downloaded build has none of them, so MELLOTRON and D500 are silent.

- The workflow makes the two `.bin` files once with `make-tapes.py` and `make-data.py`, from their pinned commits, and every package carries them where that platform's app finds them (first run copies on Android).
- A sound bank ships only if its licence allows it and its notice is in; FF14's bank doesn't ship until its source is proven free *(default)*.

## Checks before publishing

- Every existing CI check passes; each package script's own checks pass (libraries, notices, glibc limit).
- Each program is the right architecture and shows the version; Windows and Linux builds start and stay up.
- No package holds a ROM, a signing key, or anything from the git-ignored folders.
- Each package's list of synths and factory data matches the repo: data kept outside git must be fetched by the build or the build fails.

## Needs the user

- **Android key:** updates install over each other only if every APK has the same signature. The user makes the key and stores it as GitHub secrets; it never enters the repo or a log. Until then the APK is signed with a throwaway key, and the page says to uninstall the old one first.
- **PICO M1 and PICO D5: decided 2026-12-29.** They ship without any ROM data, in EXTRA SYNTHS (off by default); with the owner's ROMs loaded they list themselves, so one build serves both. **MELLOTRON and D500 ship with their sound files**, each with its licence notice.
- **D500** is AGPL-3.0: allowed in a GPL-3.0 app; its notice ships and the page links the source of the exact commit.

## Help

README's download section and the manual's install section name the files. No in-app text changes.

## Out of scope

Automatic updates inside the app, stores, macOS, publishing upstream.
