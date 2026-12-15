# The engine

How Marco & The Galaxy Dragon came to run on krkr2: what Kirikiri is, what
the game asked of the engine, and what broke on the way. Each change is
described with its commit in [engine changes](engine-changes.md).

## Kirikiri, Kirikiri Z and krkr2

Kirikiri is an engine created by W.Dee and widely used for Japanese visual
novels; Kirikiri Z is its later branch. A Kirikiri game is mostly data: its
logic is written in TJS2, the engine's scripting language, its scenarios and
images are files in archives, and only the engine and its plugins are
Windows programs. Many games add plugins of their own, as DLLs next to the
executable.

[krkr2](https://github.com/2468785842/krkr2) is an open-source Kirikiri
engine that also runs on Android. This repository starts from its port for
Fate/stay night and Fate/hollow ataraxia, whose
[engine page](https://github.com/voyevoda-atelier/fate-stay-night-hollow-ataraxia/blob/main/docs/port/engine.md)
tells how that fork came about.

## What the game is made of

- **Engine**: Kirikiri Z, revision 1993 of March 2020 according to the
  game's `enginerev.ini`, with wamsoft's KAGEX 3.27 scripts and their
  "KAGEnvironment" scene system.
- **Scripts**: almost every `.tjs` file is compiled TJS2 bytecode; some text
  files use Kirikiri's scrambled text modes.
- **Scenarios**: `.scn` files in the PSB format, one per scene, each line
  holding the five languages. Interface images are `.pimg` files, PSB too.
- **Archives**: eleven unencrypted XP3 archives. The `.sig` signature files
  next to them are checked by nothing the game runs.
- **Media**: PNG, JPEG and TLG5 images; Ogg Vorbis sound; WMV videos (WMV3
  picture, WMA or WMA Pro sound), 1920×1080 for the cutscenes; two `.amv`
  animations.
- **Plugins**: 27 DLLs in `plugin/` (see [below](#the-games-plugins)), and
  two Unity programs for the minigames.

## The first try

On 10 December 2026 the game was started with the Fate app, on an emulator,
with the engine unchanged. krkr2 opened the archives and ran the compiled
scripts as they were: more than a hundred of the game's system scripts ran
before it stopped in the game's `WIN32DialogEX` class, which builds on a
`WIN32Dialog` class that in krkr2 only had `messageBox`. Behind it waited a
compatibility layer that builds a debug console out of Windows dialogs.

With workarounds in a test patch (an empty dialog class, the executable's
`debugwin=no` option set from a replacement configuration script, a fake
`Process` class), the start-up scripts finished and the title logo
appeared. The title's video loop then crashed the app inside FFmpeg (see
[the seek crash](#the-seek-crash)). The scenarios were reached later, once
the game had its own `marco` app with the plugins below.

So the engine itself was not the obstacle: what was missing were options the
Windows executable carries built in, the functions of a few plugins, and two
video defects. Each was added to krkr2 rather than worked around in the
game's scripts; the only script the port replaces is the one that starts the
minigames.

## Start-up options

A Kirikiri Z executable carries default options in a plain text block
(`key="value"`), which scripts read with `System.getArgument`. krkr2 has no
such executable on Android and did not read them, so the scripts saw no
options at all, and with no `debugwin=no` they went on to build the debug
console. The `marco` flavor now sets the executable's options at start-up,
except the Steam one
([engine changes](engine-changes.md#a-marco-flavor-and-the-executables-built-in-options)).

The start-up script also mounts `patch.xp3`, then `patch2.xp3`,
`patch3.xp3`… as long as they exist, their files taking precedence: this is
how the port adds its one script without touching the game's archives. And
before linking a plugin it checks that the plugin's file exists, so the
game's `plugin/` folder has to be on the phone even though no DLL is loaded.

## Character sprites: the `.pbd` data packs

Character sprites were the next missing piece. The game draws them from
layered images: each set of layers is described by a `.pbd` file (102 of
them), which the sprite script reads with `Scripts.loadDataPack`, a function of wamsoft's
`PackinOne.dll`. The format is not published, and no free implementation
reading it was found.

It was recovered by disassembling the original module (with Ghidra). A
`.pbd` is a 16-byte header ("TJS/", a compression character, a version, a
random salt, a cipher kind and the length of an IV), then a body encrypted
with a ChaCha stream cipher (ChaCha8 in this game) whose key is a BLAKE2s
hash of the IV keyed with the salt, and whose nonce is an XXH32 hash. Under the cipher are LZ4
blocks, and under those one serialized TJS value (here a list of layers with
their sizes and positions), in which each type byte is followed by a check
byte drawn from the salt. There is no secret key: everything needed is in
each file. The cipher stops casual reading, not analysis.

A prototype reader decoded the 102 files of the game with every check byte
right; the engine's reader, written next, gives the same results, and the
standing sprites and the small faces of the text window appeared on
screen. The format is detailed in the plugin notes,
[`docs/reference/plugins.md`](../reference/plugins.md) (in Chinese, like the
rest of that upstream file), and in
[engine changes](engine-changes.md#data-packs-scriptsloaddatapack).

## 1080p video cut to a quarter

The opening cutscene, 1920×1080, showed only its top-left quarter, at full
scale, in the top-left quarter of the screen; the 960×540 title loop was
fine. Temporary traces found the right size everywhere in the engine and
the scripts, which first pointed at the OpenGL drawing of the video
texture. That lead was wrong.

The cause was in the video player krkr2 inherits from Kodi. Above
1400×720 pixels at 30 frames per second, it asks FFmpeg to decode at half
width and half height, a quarter of the picture; the guard meant to limit
this to some platforms is never defined here, so it applied everywhere.
FFmpeg 3.3.9 halves the size it reports before it finds out that WMV3/VC-1
cannot decode smaller: the frames came out at 1920×1080, announced as
960×540, and the player copied a quarter of each. The fix is to never ask
for half resolution. The cutscenes now play whole, at about half of one
emulator core
([engine changes](engine-changes.md#videos-at-full-resolution)).

## The seek crash

The title screen's video loop, a 15.4-second WMV file, crashed the app
13.6 seconds after it was loaded: the player asked for a forward seek to
32.8 seconds, past the last entry of the file's index, and FFmpeg read the
index entry at position -1. In FFmpeg 3.3.9, `ff_seek_frame_binary` declares
`pos_min` and `pos_max` with `av_uninit`; from that, clang concludes that
one branch cannot happen and drops the `index >= 0` test.

A bound in the player's `SeekTime` avoided it first. The real fix went into
the vcpkg port of FFmpeg: both variables are initialised, as later FFmpeg
releases do (`vcpkg/ports/ffmpeg/0002-seek-binary-init.patch`, port version
2), and the bound was removed. A small test program linked to the project's
FFmpeg crashed before the patch and read to the end after it. Why the player
asked for 32.8 seconds in the first place was not found
([engine changes](engine-changes.md#the-wmv-seek-crash)).

## The game's plugins

The game ships 27 Windows DLLs. None is loaded on Android; this is what each
one does for the game and what the engine does instead.

| Plugin | What it does for this game | In this engine |
|---|---|---|
| KAGParserEx, psbfile, psd, layerExDraw, windowEx, getSample | scenario parser, PSB files, drawing… | already in krkr2 |
| TextRender | text of choices and cutscene subtitles | in krkr2; alignment and size added |
| PackinOne | fourteen plugins in one file, among them the data packs of the sprites, the alpha functions of `layerExBTOA` and `Layer.modulate` | mapped to the built-in modules; data packs, the rest of `layerExBTOA` and `Layer.modulate` added; five modules not implemented, never reached by this game |
| AlphaMovie | the two `.amv` speed-line animations, drawn over 24 of the 33 scenarios | added (wamsoft's source) |
| getLangName | the system's language, for the first start | added |
| win32dialog | Windows dialogs, used by the debug console | a class that loads and shows nothing |
| crypt, windowExChild | encrypting the argument of the Unity minigames, showing them in a child window | not implemented: the minigames are skipped in this version |
| extrans, extNagano | extra transitions | not needed: the scenarios only use the built-in `crossfade` and `universal` |
| kztouch, menu | touch events, menu bar | not loaded: krkr2 has its own touch handling, and there is no menu bar on Android |
| k2compat | Kirikiri 2 compatibility, debug console | the DLL is not loaded; the game's compatibility scripts run, and their debug console stays off with the `debugwin` option |
| SteamDrawDevice, krkrsteam | Steam | not loaded: Steam stays off |
| wuvorbis, wuopus | audio decoders | not needed: every sound is Ogg Vorbis, which krkr2 decodes |
| lzfs, multiimage, kagexopt, krmovie, win32ole | none in practice | — |

The smaller gaps, each found by an exception in the log:

- `Layer.fillAlpha` (from `layerExBTOA`), which the video script calls for
  the frames of opaque videos, raised an exception at the first frame;
- the settings screen raised six exceptions each time it opened, because it
  calls `Layer.modulate` without checking that it exists;
- the first autosave failed because `fstat.copyFile` threw instead of
  returning false for a missing file;
- choice captions were drawn in the corner of their buttons, because
  krkr2's `TextRender` ignored the `align`, `valign` and `fontsize` keys;
- with `getLangName` added, the first start always fell back to English: it
  returned a locale tag where the game expects an English language name.

## Notes for other Kirikiri Z games

- KAGEX scenarios: the jump labels inside a scene are numbers of save
  points, not line indexes.
- Layer stacking of scene objects is sorted in script; on equal keys the
  order depends on the C++ library's sort.
- `.amv` files are described by wamsoft's AlphaMovie source (JPEG-like
  frames with alpha and a non-standard DC prediction).

## Where the code is

| What | Where |
|---|---|
| Flavor selection, built-in options | `cpp/core/environ/cocos2d/AppDelegate.cpp` |
| `PackinOne.dll` mapping | `cpp/core/plugin/ncbind.cpp` |
| New plugins | `cpp/plugins/tjsDataPack.cpp`, `AlphaMovie.cpp`, `getLangName.cpp` |
| Changed plugins | `cpp/plugins/layerExBTOA.cpp`, `layerExImage.cpp`, `TextRender.cpp`, `win32dialog.cpp`, `fstat/main.cpp` |
| Video player | `cpp/core/movie/ffmpeg/FactoryCodec.cpp`, `DemuxFFmpeg.cpp` |
| FFmpeg port | `vcpkg/ports/ffmpeg/` |
| Android flavor | `platforms/android/app/build.gradle`, `platforms/android/app/res-marco/` |
| Script patch | `tools/port/marco/` |
