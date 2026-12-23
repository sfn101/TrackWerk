# Own identity: name and icons

Written 2026-12-20 from the roadmap item "Own identity" (agreed 2026-11-20). Decisions made here by the spec
writer, open to the user's review.

## Goal

A name and an icon for TrackWerk DX on every platform, tested at 16 px, in one colour, on dark and light.

## Already done

- **Name:** "TrackWerk DX" since the split (commit `8a370b88`, 2026-12-06). The data folder, file formats,
  package ID and file names keep "TrackWerk" (CLAUDE.md).
- **Icon** (commit `38e57d9f`, 2026-12-06): one geometry (the TW mark with a DX badge) drawn into the SVG
  (`source/branding/trackwerk-icon.svg`), the Windows `.ico` and window icon (`shell/sdl/window_icon.h`), Android's
  adaptive foreground, background and monochrome layers, launcher, round and splash PNGs, and the store icon.

## What is left

1. **Linux desktop icons:** the hicolor PNG set (16, 24, 32, 48, 64, 128, 256 px) and the SVG, and a `.desktop`
   file named for TrackWerk DX. The only `.desktop` in the repo is upstream's
   (`release-tools/1.2/linux/packaging/org.kidbunka.TrackWerk.desktop`); ours gets its own ID in the Linux
   package, and upstream's file stays untouched.
2. **PortMaster and handheld icons:** the PortMaster port's image (its `screenshot.png` / cover in the port
   folder) from the same geometry.
3. **Favicon** for the website (`website-and-guide.md`): 16, 32 and SVG, from the same geometry. Upstream's
   `docs/site/assets/favicon.svg` goes away with their site.
4. **The 16 px test:** a test sheet (the same script that draws the icons) shows the icon at 16, 24, 32 px, in one
   colour, on a dark and a light ground. Checked by eye once, saved as `source/branding/icon-test-sheet.png`.

## Controls and screens

None.

## File format and version

None.

## Platforms

Linux desktop and handhelds gain icons; Windows and Android are done.

## Owns / doesn't own

- Owns: the remaining icon files.
- Doesn't own: the Synth Lab's icon (done, `c35148b0`), the website itself.

## Help

None.

## Tests

- CI's Linux package check lists the icon files it installs.
- `build-windows.ps1` already checks the Windows icon.

## Out of scope

- Renaming files, folders, the package ID or file extensions (the user's decision: they keep "TrackWerk").
- A new logo.
