# Engine changes

What this repository adds to the engine for Marco & The Galaxy Dragon, on top
of the Fate/stay night & Fate/hollow ataraxia port (its twenty earlier
changes are documented in
[that repository](https://github.com/voyevoda-atelier/fate-stay-night-hollow-ataraxia/blob/main/docs/port/engine-changes.md)).
Twelve commits, made between 10 and 15 December 2026; several chapters below
cover more than one. Each chapter gives the symptom, the cause, the fix, the
files, the commits in this repository and how it was checked.

"The emulator" is an Android 17 emulator (arm64) set up like the phone,
2448×1848 at 420 dpi, without sound output. Everything below was checked
there. The game was then launched on the phone (a foldable Android phone,
Android 17), where no defect was noticed; no chapter claims more than
that for the phone.

Most of these changes are not specific to the game: they help any Kirikiri Z
game built on wamsoft's KAGEX scripts.

## Contents

1. [A `marco` flavor and the executable's built-in options](#a-marco-flavor-and-the-executables-built-in-options)
2. [`PackinOne.dll`](#packinonedll)
3. [Data packs (`Scripts.loadDataPack`)](#data-packs-scriptsloaddatapack)
4. [The rest of `layerExBTOA`](#the-rest-of-layerexbtoa)
5. [`AlphaMovie`](#alphamovie)
6. [`getLangName`](#getlangname)
7. [A `WIN32Dialog` that loads](#a-win32dialog-that-loads)
8. [`fstat.copyFile` with a missing source](#fstatcopyfile-with-a-missing-source)
9. [Videos at full resolution](#videos-at-full-resolution)
10. [The WMV seek crash](#the-wmv-seek-crash)
11. [`Layer.modulate`](#layermodulate)
12. [Text renderer: alignment and font size](#text-renderer-alignment-and-font-size)
13. [60 frames per second](#60-frames-per-second)
14. [Launcher icon](#launcher-icon)

---

## A `marco` flavor and the executable's built-in options

Commit `70b77a9`.

- **Symptom**: the game needs its own app and data folder; and run with the
  Fate app, its start-up scripts went down Windows-only paths (a debug
  console made of Win32 dialogs) and stopped.
- **Cause**: a Kirikiri Z executable carries default options in a text block
  (`readencoding`, `debugwin`, `wsrecreate`…), which the scripts read with
  `System.getArgument`. krkr2 has no executable on Android and does not read
  that block, so the scripts saw no options at all (for example no
  `-debugwin=no`).
- **Fix**: a Gradle flavor `marco` (application id `org.github.krkr2.marco`,
  data folder `MarcoGalaxyDragon/`, own name and permission text), and, for
  that package only, the same options set at start-up as the executable's:
  `readencoding=Shift_JIS`, `debugwin=no`, `hkupdaterect=""`,
  `wsrecreate=yes`, `ghcompact=yes`, `bitmapallocator=separateheap`,
  `bitmapheapsize=0`. The executable's `steam=yes` is left out on purpose
  (see [decisions](decisions.md#steam-stays-off)).
- **Files**: `cpp/core/environ/cocos2d/AppDelegate.cpp`,
  `platforms/android/app/build.gradle`, `platforms/android/app/res-marco/values*/strings.xml`.
- **Checked**: on the emulator the start-up scripts finish and the title
  screen appears; the Fate flavors built too (not run on a device since).

## `PackinOne.dll`

Commit `70b77a9`.

- **Symptom**: the game links `PackinOne.dll`, which krkr2 did not know.
- **Cause**: wamsoft's `PackinOne.dll` bundles fourteen plugins in one file
  (addFont, csvParser, fstat, layerExBTOA, layerExImage, layerExRaster,
  process, proxyfs, savestruct, scriptsEx, shrinkCopy, systemEx, tjsDataPack,
  tlgSliceLoader).
- **Fix**: linking `PackinOne.dll` loads the built-in modules it bundles that
  krkr2 has: addFont, csvParser, fstat, layerExBTOA, layerExImage, saveStruct,
  scriptsEx and tjsDataPack (new, below). layerExRaster, process, proxyfs,
  shrinkCopy and systemEx are not implemented; tlgSliceLoader is not needed
  by this game (its sprite images are never smaller than their layers).
- **Files**: `cpp/core/plugin/ncbind.cpp`, `docs/reference/plugins.md`.
- **Checked**: the game's scripts were searched for every call to the missing
  modules: each is either checked first, inside an error handler, or in code
  the game never runs (see the [game page](games/marco-and-the-galaxy-dragon.md#known-issues)).

## Data packs (`Scripts.loadDataPack`)

Commits `70b77a9`, `d53595b`, `00dface`.

- **Symptom**: no character sprite could be shown. Sprites are described by
  `.pbd` files (layer lists of the original layered images), which the
  game's sprite script reads with `Scripts.loadDataPack`, a function of
  `PackinOne.dll`.
- **Cause**: the format is not published and no free implementation reading
  it was found.
- **Fix**: `Scripts.loadDataPack(storage, options)`, written from a
  disassembly of the original module. A 16-byte header ("TJS/", compression
  character, version, salt, cipher kind, IV length), then a body encrypted
  with a ChaCha-based stream cipher (key: BLAKE2s of the IV keyed with the
  salt; nonce: XXH32), compressed in LZ4 blocks, holding one serialized TJS
  value whose type bytes are each followed by a check byte. **There is no
  secret key**: everything needed is in each file (a game may pass an IV of
  its own through the options; this one does not). Later commits: the
  compression character `n` means "stored" (the original looks it up in the
  table `n4`; every file of this game uses `4`), nesting and unpacked size
  are bounded against malformed files (256 levels, 256 MiB), and a comment is
  made precise. Saving data packs is not implemented: this game checks for
  `saveDataPack` before saving with it and writes its usual `.ksd` saves
  without it.
- **Files**: `cpp/plugins/tjsDataPack.cpp` (new), `cpp/plugins/CMakeLists.txt`,
  `docs/reference/plugins.md`.
- **Checked**: a prototype of the same reader, written first, decoded the 102
  `.pbd` files of the game with every check byte right, and the engine's
  reader gave the same results on them; on the emulator, standing sprites
  and the faces of the text window are shown.

## The rest of `layerExBTOA`

Commit `70b77a9`.

- **Symptom**: an opaque video raised an exception at its first frame.
- **Cause**: the video script calls `Layer.fillAlpha` for the frames of
  opaque videos; krkr2's `layerExBTOA` only had `clipAlphaRect`.
- **Fix**: `fillAlpha`, `copyRightBlueToLeftAlpha`, `copyBottomBlueToTopAlpha`
  and `copyAlphaToProvince`, following wamsoft's free `layerExBTOA` source,
  on the native layer interface, limited to the clip rectangle and the image.
  `overwrapRect`, `fillByProvince`, `fillToProvince` are not implemented.
- **Files**: `cpp/plugins/layerExBTOA.cpp`, `docs/reference/plugins.md`.
- **Checked**: on the emulator, the title loop and the cutscenes are drawn.

## `AlphaMovie`

Commit `70b77a9` (provenance notes in `8b3d320`).

- **Symptom**: the game plays two `.amv` animations (speed lines over the
  picture, used in 24 of its 33 scenarios), which krkr2 could not play.
- **Fix**: [wamsoft/AlphaMovie](https://github.com/wamsoft/AlphaMovie)
  (commit `0a91088`), licensed like the Kirikiri core, imported with the
  changes krkr2 needs (module name, stream class), each marked "krkr2:". Its
  author describes it as a reimplementation made from a decompilation of the
  closed-source `AlphaMovie.dll`.
- **Files**: `cpp/plugins/AlphaMovie.cpp` (new), `cpp/plugins/CMakeLists.txt`,
  `docs/reference/plugins.md`.
- **Checked**: on the emulator, both animations seen over their scenes, at
  normal speed.

## `getLangName`

Commits `70b77a9`, `8b3d320`.

- **Symptom**: the game's first start picks the text language from the
  system's, through `System.getCurrentUILangName()` (`getLangName.dll`).
  First missing, then, once added, always falling back to English.
- **Cause**: the Windows plugin returns the English name of the language
  ("French", "Japanese"…), which the game's scripts match against names such
  as "japanese"; the first version here returned a locale tag ("fr-fr"),
  which matched nothing.
- **Fix**: map the language code of the Android locale to the same English
  names (27 languages; the code itself is returned otherwise).
- **Files**: `cpp/plugins/getLangName.cpp` (new), `cpp/plugins/CMakeLists.txt`,
  `docs/reference/plugins.md`.
- **Checked**: on the emulator, a French system gives French text (English
  menus, as on Windows) and an English system English. Windows may name a
  few languages more precisely (for example the two Chinese scripts); this
  does not matter for this game.

## A `WIN32Dialog` that loads

Commit `70b77a9`.

- **Symptom**: the game's scripts stopped while loading wamsoft's
  `win32dialog.tjs` and the compatibility layer that builds a debug console
  out of Win32 dialogs.
- **Cause**: krkr2's `WIN32Dialog` class only had `messageBox`.
- **Fix**: the members those scripts touch while loading (`Header`, `Items`,
  `Bitmap` sub-classes, constructor, `open()` that answers "cancelled",
  `close()`…). No dialog is ever shown.
- **Files**: `cpp/plugins/win32dialog.cpp`, `docs/reference/plugins.md`.
- **Checked**: on the emulator the start-up scripts go on to the title
  screen. The class is also loaded when Fate/stay night starts; Fate was not
  run on a device after this change.

## `fstat.copyFile` with a missing source

Commit `6f9a0d3`.

- **Symptom**: the first autosave failed with an exception.
- **Cause**: `copyFile` of a file that does not exist threw "Not supported
  media type" (from the empty path it resolved to) instead of returning
  false.
- **Fix**: an unknown source makes `copyFile` and `copyFileNoNormalize`
  return false.
- **Files**: `cpp/plugins/fstat/main.cpp`.
- **Checked**: on the emulator, autosaves without error.

## Videos at full resolution

Commit `37c1bb5`.

- **Symptom**: the 1920×1080 cutscenes showed only their top-left quarter,
  at full scale, in the top-left quarter of the screen. The 960×540 title
  loop was fine.
- **Cause**: the video player inherited from Kodi asks FFmpeg for
  half-resolution decoding above 1400×720 at 30 frames per second, on every
  platform here (the guard meant to limit it is never defined). FFmpeg 3.3.9
  halves the size it reports before finding out that WMV3/VC-1 cannot be
  decoded smaller: frames come out at 1920×1080, announced as 960×540, and
  one quarter is copied.
- **Fix**: never ask for half resolution.
- **Files**: `cpp/core/movie/ffmpeg/FactoryCodec.cpp`.
- **Checked**: on the emulator, cutscenes whole, title loop and still
  pictures unchanged; one reading at 24 frames per second with no frame
  dropped. For the two Fate games this changes nothing: their videos are
  either below the threshold or in a format this setting does not
  concern (checked from the files' formats, not on a device).

## The WMV seek crash

Commits `70b77a9` (first workaround), `6a07e5a` (fix).

- **Symptom**: the app crashed in FFmpeg about 13 seconds after the title
  loop started, during a forward seek past the last index entry of the WMV
  file.
- **Cause**: in FFmpeg 3.3.9, `ff_seek_frame_binary` declares `pos_min` and
  `pos_max` with `av_uninit`; clang then drops the `index >= 0` test and the
  code reads the index entry at -1.
- **Fix**: first a bound in the player's `SeekTime`; then the real fix, in
  the vcpkg port of FFmpeg: initialise both variables, as later FFmpeg
  releases do (`vcpkg/ports/ffmpeg/0002-seek-binary-init.patch`, port version
  2), and the bound removed.
- **Files**: `cpp/core/movie/ffmpeg/DemuxFFmpeg.cpp`,
  `vcpkg/ports/ffmpeg/0002-seek-binary-init.patch`, `portfile.cmake`,
  `vcpkg.json`.
- **Checked**: the crash was reproduced and then gone with a small test
  program linked to the project's FFmpeg on the emulator; the title loop
  runs for minutes. Why the player asked for that position in the first
  place was not found. The fix concerns every format that uses this seek
  function, the Fate games' included.

## `Layer.modulate`

Commits `bc3ec33`, `0a46ec5`.

- **Symptom**: each opening of the settings screen raised six exceptions,
  and the checkboxes had no tint when pressed.
- **Cause**: KAGEX's options script calls `Layer.modulate` (from
  `layerExImage`) without checking that it exists.
- **Fix**: `Layer.modulate(hue, saturation, luminance)`, adapted from the
  free source of [wamsoft/layerExImage](https://github.com/wamsoft/layerExImage)
  (commit `3aff625`, licensed like the Kirikiri core) so that the arithmetic
  matches the Windows plugin. That code takes its colour conversion from
  CxImage; its notice is in `cpp/plugins/layerExImage.CxImage-LICENSE.txt`,
  identical to the one wamsoft distributes. Two known differences with the
  Windows plugin are written in the code: additive-alpha layers are
  converted from premultiplied colour around the call, and results out of
  range are clamped instead of wrapped to a byte.
- **Files**: `cpp/plugins/layerExImage.cpp`,
  `cpp/plugins/layerExImage.CxImage-LICENSE.txt` (new).
- **Checked**: on the emulator, no exception, and the pressed tint is seen.
  The Fate games do not link this plugin.

## Text renderer: alignment and font size

Commits `486364a`, `33b2451`.

- **Symptom**: the captions of a choice were drawn in the top-left corner of
  their buttons, across the frame, at the default size.
- **Cause**: KAGEX passes `align`, `valign` and `fontsize` to the
  `TextRender` plugin's `setDefault` and expects the caption centred; krkr2's
  implementation ignored the three keys. The original plugin, disassembled to
  check this, reads them in lower case: `align` 0 centres each line, 1
  aligns it right, any other value leaves it; `valign` 0 centres the whole
  block, 1 puts it at the bottom, any other value leaves it.
- **Fix**: `align`, `valign` and `fontsize` are read, and the text is placed
  once laid out. A second commit, after a review against the original, only
  moves the text for the values 0 and 1; vertical text is not placed here.
  The cutscene subtitles of this game go through the same call: they are now
  drawn at the size (37) and centred as their files ask, where they were at
  size 24 on the left before.
- **Files**: `cpp/plugins/TextRender.cpp`.
- **Checked**: on the emulator, captions centred, then each branch of the
  choice followed to where they join again. The subtitles were not looked at on the emulator after this
  change; on the phone no defect was noticed in them. The second
  commit was compiled, not run (it only changes values this game does not
  use, and vertical text). The plugin still reads some other style keys
  under other names than the original (colours, line spacing, ruby sizes).
  The Fate games do not use this plugin.

## 60 frames per second

Commits `d91cdd4`, `7dd4399`.

- **Symptom**: on the phone, the game looked as if it ran slightly under 30
  frames per second, and the uneven motion made reading unpleasant.
- **Cause**: the Fate port limited the engine to 30 frames per second to save
  power. Above 1/60 s per frame, cocos2d-x keeps that pace with
  `Thread.sleep` (`Cocos2dxRenderer.java`), which does not follow the
  display: on the emulator, 28.8 to 29.5 pictures per second, each
  shown for two refreshes, sometimes three or one.
- **Fix**: `fps_limit` defaults to 60, first in the `marco` flavor, then in
  all of them. The sleep is then skipped and the display sets the pace. A
  `Kirikiroid2Preference.xml` next to `data.xp3` still overrides it.
- **Files**: `cpp/core/environ/ConfigManager/PreferenceDefaults.inc`,
  `cpp/core/environ/cocos2d/AppDelegate.cpp`, `cpp/core/environ/cocos2d/MainScene.cpp`.
- **Checked**: on the phone, with `fps_limit` set to 60 by that file and the
  earlier app: the player found it much better, and the last four of six
  two-second samples showed one new picture at every refresh (60.0 per
  second). The battery stayed at about 29.5 °C over four minutes. On the
  emulator, the new app runs the title screen at 60 without the file, and
  goes back to the 30 limit with a file asking for it.

## Launcher icon

Commit `4ce507f`.

- The `marco` flavor's adaptive icon: the game's English title logo, laid out
  on three lines on a white background, kept within 90% of the visible area,
  plus a monochrome layer and a legacy square icon. Chosen by the author
  among several layouts. It is the game's artwork: see
  [decisions](decisions.md#the-launcher-icon-uses-the-games-title-logo).
- **Files**: `platforms/android/app/res-marco/mipmap-*/` (20 PNG).
- **Checked**: on the emulator's launcher, readable and not cropped.
