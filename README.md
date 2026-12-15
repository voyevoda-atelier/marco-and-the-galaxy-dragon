# Marco & The Galaxy Dragon on phones

Marco is an orphan who cannot remember her past. She roams space in search
of treasure with Arco, a dragon who reigns over the whole galaxy, until a
lead on her mother takes them both to Earth, the planet she comes from. It
is a short visual novel (about seven hours) by TOKYOTOON, told with Japanese
voices and full-screen animated cutscenes.

You need your own copy of the Steam edition and a computer to build the app.
The two minigames are skipped for now.

The game runs on Kirikiri Z, the later branch of Kirikiri, an engine created
by W.Dee and widely used for Japanese visual novels. Its scripts, scenarios
and images are data; only the engine and its plugins are Windows programs.
This project replaces those with krkr2, an open-source Kirikiri engine that
also runs on Android, and adds what this game was missing: the format of its
character sprites, its transparent animations, full-size 1080p video.

> Unofficial fan project, not affiliated with TOKYOTOON or its publishers. No
> APK and no game file is provided. The one exception is the launcher icons,
> made from the title logos of this game and of the two Fate games whose port
> this one builds on ([why](docs/port/decisions.md#the-launcher-icon-uses-the-games-title-logo)).

Every engine feature the story uses was checked on an Android 17 emulator
set up like a foldable phone, without sound, by jumping to the scenes that
use it. The game was then launched on a foldable phone (Android 17, arm64),
where no defect was noticed in the picture, the sound or the subtitles; it
has not yet been played from start to finish on any device.

- **Buy the game**: [Steam](https://store.steampowered.com/app/1202540/)
  (tested with Steam build 6011021; other editions were not tried).
- **About the game**: [VNDB v26902](https://vndb.org/v26902) (Japanese title
  *Marco to Ginga Ryuu*, 2020).
- **Documentation**: [`docs/port/`](docs/port/README.md).

## Contents

- [Getting started](#getting-started)
- [Languages](#languages)
- [How the port works](#how-the-port-works)
- [Building (Android)](#building-android)
- [Known limitations](#known-limitations)
- [Requests and feedback](#requests-and-feedback)
- [Credits and licences](#credits-and-licences)
- [Upstream documentation](#upstream-documentation)

## Getting started

There is no ready-made APK: you build the app once, then copy your own game
files to the phone.

1. Build the app (`assembleMarcoDebug`, see [below](#building-android)) and
   install it with `adb install`.
2. Build `patch2.xp3`, the Android script patch, with
   `python3 tools/port/marco/make_patch2.py patch2.xp3` (it reads nothing
   from the game).
3. Copy the game's eleven `.xp3` archives, its `plugin/` folder and
   `patch2.xp3` to `/sdcard/MarcoGalaxyDragon/` on the phone (about 8.8 GB).
   The `plugin/` folder is needed because the game's scripts check that a
   plugin file exists before using a feature; the Windows DLLs themselves
   are never loaded.
4. Open the app and grant file access when asked.

Saves go to `/sdcard/MarcoGalaxyDragon/savedata/`. The step-by-step guide,
with the exact file list and a troubleshooting table, is
[`docs/port/getting-started.md`](docs/port/getting-started.md); the game's
files, saves and Steam features are described on
[the game page](docs/port/games/marco-and-the-galaxy-dragon.md).

| | |
|---|---|
| Android flavor | `marco` |
| Android package | `org.github.krkr2.marco` |
| Android data folder | `/sdcard/MarcoGalaxyDragon/` |

## Languages

The game's files hold Japanese, English, simplified Chinese, traditional
Chinese and French text. French has no interface of its own: with French
text the menus are in English, as on Windows (the Steam page lists French
for subtitles only). Change the language in the game's settings.

On first start the game follows the system's language. Only French and
English systems were tried. A phone set to traditional Chinese should start
in simplified Chinese, because the app gives the game the same name,
"Chinese", for both scripts; switch to traditional Chinese in the settings.

## How the port works

The game, as Steam ships it, is a Kirikiri Z executable, eleven unencrypted
archives, compiled TJS2 scripts, scenarios in the PSB format, 27 plugin DLLs
and two Unity minigames. krkr2 could already read the archives and run the
compiled scripts: on a first try, more than a hundred of the game's scripts
ran before it stopped on a Windows dialog class. What
followed, told in [the engine](docs/port/engine.md):

- **Start-up**: a `marco` flavor that starts the game from its own folder
  and supplies the options the Windows executable carries built in.
- **Plugins**: what the game asks of its DLLs is built into the engine:
  `Scripts.loadDataPack` for the encrypted `.pbd` files that lay out the
  character sprites (format recovered from the original module; no secret
  key is involved), the rest of `layerExBTOA`, `AlphaMovie` for the `.amv`
  speed-line animations, `getLangName`, `Layer.modulate`, and a
  `WIN32Dialog` class that loads without showing anything.
- **Video**: 1080p cutscenes decoded at full size (only their top-left
  quarter was shown), and a crash when seeking in WMV files fixed in the
  bundled FFmpeg.
- **Text**: choice captions and cutscene subtitles centred and sized as the
  game asks.
- **Saves**: a file copy that fails no longer makes the first autosave fail.
- **Minigames**: the script tag that starts them is replaced by
  `patch2.xp3`, which skips them; the story does not use their result.
  Adapting them is planned for a later version
  ([details](docs/port/games/marco-and-the-galaxy-dragon.md#the-two-minigames)).

Most of these changes help any Kirikiri Z game built on wamsoft's KAGEX
scripts. One chapter per change, with its commit:
[`docs/port/engine-changes.md`](docs/port/engine-changes.md).

## Building (Android)

Building was only done on macOS (Apple silicon). The tools are those of the
Fate port: git, JDK 17, the Android SDK with NDK `28.0.13004108` and CMake
exactly `3.31.1`, ninja, bison 3.8 or later, yasm, python3, a host C/C++
compiler and [vcpkg](https://learn.microsoft.com/vcpkg/) at commit
`7cc5ff8668babd02224d51af40d32f5e0b07868c`; see
[`docs/port/android.md`](docs/port/android.md).

```bash
git clone <this repository> && cd <its folder>
# JDK 17, bison >= 3.8, CMake 3.31.1 and vcpkg on PATH; for example on macOS
# with Homebrew (set VCPKG_ROOT first if vcpkg is not in ~/vcpkg):
source tools/port/android/android-env.sh

./platforms/android/gradlew -p ./platforms/android --console=plain \
  -Pkrkr2.androidAbis=arm64-v8a assembleMarcoDebug
adb install -r platforms/android/out/android/app/outputs/apk/marco/debug/krkr2-marco-1.5.0-arm64-v8a.apk
```

The `marco` flavor was built this way from a fresh clone on 15 December
2026 (exit code 0, 5 min 35 s, with 21 of the 108 vcpkg packages already in
the cache); that APK has not been run. The Fate flavors, still in the code,
are documented in the Fate repository.

## Known limitations

- **Minigames**: skipped in this version, planned for a later one.
- **Steam features**: no achievements and no Steam Cloud. The game's scripts
  only load the Steam plugin when the Windows executable asks for it, which
  the Android app does not; the game then runs with them off, without error.
- Parts of wamsoft's `PackinOne.dll` are not implemented (`layerExRaster`,
  `process`, `proxyfs`, `shrinkCopy`, `systemEx`, saving data packs): this
  game's scripts either check for them first or only call them from code the
  player cannot reach.
- The text renderer still ignores some style keys the original plugin reads
  (colours, line spacing, ruby sizes); for the cutscene subtitles the values
  ignored match the defaults.
- Only the `arm64-v8a` ABI has been built.

More on [the game page](docs/port/games/marco-and-the-galaxy-dragon.md#known-issues).

## Requests and feedback

This is a hobby project, done in spare time, with no promise of support.

- **Something does not work**: open an issue and say which edition of the
  game you have, your phone and Android version, and what you see.
- **Another platform** (iOS, or a desktop build): open an issue. The engine
  is cross-platform, and other targets can be looked at if there is
  interest.
- **Another visual novel** you would like to play on a phone: requests are
  welcome as issues too. Whether it is feasible depends on the game's
  engine.
- **Rights holders**: to have something removed from this repository (for
  example the launcher icons), open an issue saying what and why; it will be
  handled promptly.

Please do not post game files, download links or keys in issues. This
project provides no APK and no game file, and will not send any on request.

## Credits and licences

- Marco & The Galaxy Dragon is developed by TOKYOTOON and published by
  HOBIBOX and Shiravune. The game, its title and its logo belong to their
  owners; they are named here only to identify the game this port runs.
- Kirikiri / Kirikiri Z engine: W.Dee and contributors; krkr2:
  [2468785842](https://github.com/2468785842/krkr2) and contributors; parts
  come from Kirikiroid2. The Android work this repository builds on is the
  [Fate/stay night & Fate/hollow ataraxia port](https://github.com/voyevoda-atelier/fate-stay-night-hollow-ataraxia).
  Upstream's [`LICENSE`](LICENSE) file is kept unchanged (the Kirikiri
  licence followed by the licences of bundled libraries); some upstream
  files carry their own licence, detailed in the
  [Fate repository](https://github.com/voyevoda-atelier/fate-stay-night-hollow-ataraxia#credits-and-licences).
  The git history inherited from krkr2 contains upstream's test samples,
  among them files from a commercial game, removed from the tree before
  this work started
  ([details](https://github.com/voyevoda-atelier/fate-stay-night-hollow-ataraxia/blob/main/docs/port/decisions.md#files-removed-from-the-upstream-tree)).
- This repository's changes follow the licence of the file they modify,
  in most cases the Kirikiri licence. The video player in
  `cpp/core/movie/ffmpeg/` comes from XBMC/Kodi, "Copyright (C) 2005-2013
  Team XBMC", GPL v2 or later; that covers the two files changed here,
  `DemuxFFmpeg.cpp` and `FactoryCodec.cpp`, which carry no header of their
  own. The text of the GPL v2 is in
  [`cpp/core/movie/ffmpeg/COPYING`](cpp/core/movie/ffmpeg/COPYING). The
  FFmpeg patch of the vcpkg port
  (`vcpkg/ports/ffmpeg/0002-seek-binary-init.patch`) follows FFmpeg's
  licence (LGPL 2.1 or later for the file it patches). New files (the
  `tjsDataPack` and `getLangName` plugins, the Android script patch and its
  builder, the documentation, the flavor's string resources) are under the
  Kirikiri licence. The launcher icon is the game's artwork (above).
- [wamsoft/layerExBTOA](https://github.com/wamsoft/layerExBTOA) (Go Watanabe,
  licensed like the Kirikiri core): the functions added to
  `cpp/plugins/layerExBTOA.cpp` follow its source.
- [wamsoft/AlphaMovie](https://github.com/wamsoft/AlphaMovie) (T.Imoto,
  licensed like the Kirikiri core), imported with small changes in
  `cpp/plugins/AlphaMovie.cpp`. Its author describes it as a reimplementation
  made from a decompilation of the original, closed-source `AlphaMovie.dll`.
- `Layer.modulate` is adapted from
  [wamsoft/layerExImage](https://github.com/wamsoft/layerExImage) (licensed
  like the Kirikiri core), whose colour conversion comes from CxImage
  (Davide Pizzolato, zlib-style licence; notice in
  [`cpp/plugins/layerExImage.CxImage-LICENSE.txt`](cpp/plugins/layerExImage.CxImage-LICENSE.txt)).
- About the author: https://voyevoda-atelier.github.io/blog/behind-the-atelier/

## Upstream documentation

This repository is a fork and keeps upstream's files. For the engine itself
(other platforms, build tools, code formatting, plugins), see the README of
[krkr2](https://github.com/2468785842/krkr2) and the documentation index kept
in this tree, [`docs/README.md`](docs/README.md), most of which is written in
Chinese. For the Android work this repository is built on (the twenty
earlier engine changes, the build, the Fate flavors and their tools), see
the [Fate/stay night & Fate/hollow ataraxia port](https://github.com/voyevoda-atelier/fate-stay-night-hollow-ataraxia).
