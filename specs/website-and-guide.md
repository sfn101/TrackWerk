# Our website and illustrated guide

Written 2026-12-20 from the roadmap items "Our own website" (agreed 2026-12-06), "Our own guide" (agreed
2026-11-18, due since the split) and "Our illustrated guide" (agreed 2026-11-20, widened 2026-12-05). One spec for
the three. Decisions made here by the spec writer, open to the user's review.

## Goal

A TrackWerk DX website of our own: what the app is, downloads, the illustrated guide, the manual and the credits.
The guide replaces upstream's `docs/site/guide.html` for our users and replaces the dropped in-app lessons: first how
to use the app, then techniques the way people work on the M8, Polyend Tracker, OpenMPT, LittleGPTracker and
picoTracker, with the why behind each.

## Where it lives

- **GitHub Pages on `sfn101/TrackWerk`**, from a `site/` folder at the repo root, published by our own workflow.
  Free, no server, and the downloads are the fork's own releases.
- **Timing (decided 2026-12-21):** this is the **last** roadmap item, done after the software is finished. Until
  then `docs/site/` and `publish-trackwerk-website.yml` stay untouched.
- **Upstream's site is retired from our repo,** with this item: `docs/site/` and `publish-trackwerk-website.yml` are removed in the
  same branch (they stay in git history). The README's links point to the new site.
- Plain HTML and CSS, no build tool, no JavaScript framework, no trackers, no cookies. A page loads fast on a phone.

## Pages

1. **Home:** one screenshot, three lines on what TrackWerk DX is, the platforms, the download buttons.
2. **Download:** the latest unofficial Windows zip and the APK from the fork's releases (links to the release
   pages, not copies), the handheld builds when they exist, the version, and the GPL notice.
3. **Guide:** chapters below, one page each.
4. **Manual:** `source/docs/manual-en.md` rendered as one page (converted when the site is published).
5. **Credits:** from `CREDITS.md` and `docs/licenses/THIRD-PARTY-NOTICES.md`, upstream TrackWerk and PocketTracker
   credited.

## The guide

- **Part 1, using the app:** the screen map; SONG, CHAIN, PHRASE; instruments and samples; tables, grooves and
  scales; the mixer and effects; the Studio; saving, exporting and sharing. Each chapter: what it is, a screenshot,
  the buttons, a short "try this".
- **Part 2, techniques:** drum programming with CHA, PRB and RPT; basslines with LEG and slides; chords and the chord
  editor; tables as per-note sequencers; sampling and slicing (worked example: Gymno Flip); arranging a song (worked
  example: Sunset Drive); mixing to a fair level. Each with the why and how other trackers do it.
- **Raw material:** the old lessons on branch `lessons-c3`, `source/docs/lessons-en.md` in history, First Beat.
- **Screenshots:** made by the app's own canvas capture (`tools/showcase`), at 4:3 and wide mode, in the default
  theme, never edited by hand, so they update when the app changes. A script makes them all in one run.
- English first. Nothing in the app follows the guide along.

## Controls and screens

None in the app. The README and the manual's first page link the site.

## File format and version

None.

## Platforms

A web page: any browser. The Windows zip keeps its `docs\` folder with the manual.

## Owns / doesn't own

- Owns: the site, the guide, retiring upstream's site files.
- Doesn't own: the manual's text (each feature's spec writes its section), the icon (`own-identity.md`), the
  sample pack (`sample-pack.md`).

## Help

No in-app help change. The manual gains a link to the site in its first lines.

## Tests

- A link check in CI on the `site/` folder (no broken internal links, every image exists).
- The screenshot script runs headless in CI and fails if a capture is blank.

## Out of scope

- Translations.
- A forum, comments, accounts, analytics.
- Hosting files ourselves beyond GitHub releases.
- Anything sent to upstream or PocketTracker (CLAUDE.md).
