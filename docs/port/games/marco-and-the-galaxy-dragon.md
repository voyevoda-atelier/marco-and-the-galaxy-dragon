# Marco & The Galaxy Dragon

A visual novel (Japanese title *Marco to Ginga Ryuu*) developed by
TOKYOTOON and published by HOBIBOX and Shiravune, first released for
Windows in 2020; VNDB lists editions for Windows and Nintendo Switch,
none for phones. Linear story, one ending, about seven hours according to
VNDB, with Japanese voices, animated cutscenes and text in Japanese,
English, simplified and traditional Chinese and French.

- Buy it: [Steam](https://store.steampowered.com/app/1202540/)
- About it: [VNDB v26902](https://vndb.org/v26902)

This page is about running the **Steam edition** with this port. Only that
edition was tried (Steam build 6011021).

## How the game is built

- **Engine**: Kirikiri Z (engine revision 1993, March 2020, according to the
  game's own `enginerev.ini`), with wamsoft's KAGEX 3.27 scripts and their
  "KAGEnvironment" scene system.
- **Scripts**: almost every `.tjs` file is compiled TJS2 bytecode; krkr2 runs
  it as it is. The scenarios are `.scn` files in the PSB format, one per
  scene, each line carrying the five languages; the interface images are
  `.pimg` files, PSB too.
- **Archives**: eleven unencrypted XP3 archives (about 8.8 GB in all). The
  `.sig` signature files next to them are not checked by the game's scripts
  or plugins, and are not needed on the phone.
- **Images**: PNG, JPEG and TLG5. Character sprites are described by `.pbd`
  files, "data packs" of wamsoft's `PackinOne.dll` (see
  [engine changes](../engine-changes.md#data-packs-scriptsloaddatapack)).
- **Sound**: Ogg Vorbis for music, sound and voices.
- **Videos**: WMV (WMV3 video, WMA or WMA Pro sound), 1920×1080 for the
  cutscenes, with subtitles in CSV files (one column per language); two short `.amv`
  animations (speed lines) played over scenes.
- **Plugins**: the game ships 27 Windows DLLs in `plugin/`. On Android they
  are never loaded; what the scripts ask of them is built into the engine,
  see [the engine](../engine.md#the-games-plugins).
- **Minigames**: two separate Unity programs for Windows in `minigame/`.

## Files you provide

Your copy of the Steam edition, as installed on a PC. Copy to
`/sdcard/MarcoGalaxyDragon/` on the phone, all flat:

| File | From |
|---|---|
| `data.xp3`, `patch.xp3`, `bgimage.xp3`, `fgimage.xp3`, `evimage.xp3`, `evimage2.xp3`, `voice.xp3`, `video.xp3`, `video2.xp3`, `others.xp3`, `steam.xp3` | the game's folder |
| `plugin/` (the whole folder, 54 files: 27 DLLs and their `.sig`) | the game's folder |
| `patch2.xp3` | built with `tools/port/marco/make_patch2.py` (see below) |

Why `plugin/`: before using a feature, the game's start-up script checks that
the plugin's file exists (in the game's folder or in `plugin/`). Without the
folder it would take other paths than on Windows. The DLLs themselves are
never loaded.

Not needed: `minigame/` (see below), the `.sig` files of the archives,
`steam_api.dll`. The folder tested on the phone also held `marco.exe`, which
the app never runs; whether the game starts without it was not tried, so
copy it too if in doubt. The folder tested held 67 files, 8,830,143,696
bytes.

The app can also read the game from its own folder,
`Android/data/org.github.krkr2.marco/files/game/` (no permission needed);
this was not tried with this game.

## The Android script patch (`patch2.xp3`)

After its own `patch.xp3`, the game's start-up script mounts `patch2.xp3`,
`patch3.xp3`… if they exist next to `data.xp3`, and their files take
precedence. The game ships none. This port uses that hook for one script
written for it, `tools/port/marco/patch2/execunityapp.tjs`, which replaces
the game's script of the same name (see [the minigames](#the-two-minigames)).

```bash
python3 tools/port/marco/make_patch2.py patch2.xp3
```

The script reads nothing from the game. It prints the archive's SHA-256; the
archive used in every test had
`618678ad4ab7807000e50b36de5b3643ec886ada1e080727c8f907e26c4c4507`, and the
script gives the same bytes (checked on the machine the port was made on; a
different zlib could compress the archive's index differently, which would
change the checksum but not what the game reads).

## The two minigames

The story starts two minigames from one chapter. They are Unity 2019 programs
for Windows, which the game starts as separate processes, passing them an
encrypted argument, and shows in a child window. None of that exists on
Android.

**In this version they do not work: they are skipped.** The replacement
script handles the game's `execute_unity` tag itself: it writes
"execute_unity skipped on Android" to the log, stores 0 in the variable the
tag names, and returns at once. The scenario never reads that variable
back, so the story goes on exactly as after a finished minigame. On the
emulator both were skipped, the chapter went on, and the log showed no
script error.

This skip is provisional. Adapting the minigames is planned for a later
version: either rebuilding them for Android from the shipped programs (they
are Mono builds, so their code is readable) or rewriting them, and in both
cases handing the result back to the engine. No technical reason to give up
on them is known.

## Languages

The game's files hold five text languages: Japanese, English, simplified
Chinese, traditional Chinese and French. French has text and subtitles but
no interface of its own: with French text, the menus are in English, as on
Windows. The Steam page lists French for subtitles only (interface and
subtitles for the other four, voices in Japanese). Nothing in this port
changes the language.

- **First start**: the game asks the system for its language (through its
  `getLangName` plugin, built into this port) and picks it if it offers it,
  English otherwise. Only French and English systems were tried, on the
  emulator: a French system gave French text with English menus; an English
  system gave English. The app names both Chinese scripts "Chinese", so a
  phone set to traditional Chinese should start in simplified Chinese;
  change it in the settings.
- **Changing it**: in the game's own settings (language page). The menu
  offers the five languages (seen on the emulator).
- Two cutscenes have their text drawn into the picture; the game has English
  versions of both. The other cutscenes use subtitle files.

## Saves

Saves go to `savedata/` in the game's folder (`/sdcard/MarcoGalaxyDragon/savedata/`):
`data<n>.ksd` for the save slots, plus `datasc.ksd`, `data_anchor.ksd` and
`data.cfu`. Copy that folder to keep them. Saves made on Windows were not
tried.

## Steam

Achievements and Steam Cloud are not available. The game's `steam.tjs` only
loads its Steam plugin when the executable passes it a `-steam=yes` option,
which the Windows executable carries in its built-in options. The Android
app supplies the other built-in options of the executable but not that one;
the game then runs with its Steam features off, as its scripts allow, without
error.

## What was checked

**On an emulator** (Android 17, arm64, 2448×1848 at 420 dpi, set up like the
phone, without sound output), 10 to 13 December 2026. The whole story was
not played through: after the first two scenes, at normal speed and with
fast-forward, the parts that use each engine feature were reached by
jumping to them with a temporary script (removed afterwards). Seen on
screen, without script errors except where said:

- title screen, its menu and its video loop (more than 2 minutes without a
  crash);
- the start of a new game: backgrounds, event pictures, names, English text,
  character sprites and the small faces of the text window (both from the
  `.pbd` files), fast-forward, autosave;
- cutscenes in 1920×1080, shown full size with their subtitles: nine of
  them, five watched to the end (on one, 24 frames per second with no frame
  dropped; a 1080p cutscene took about half of one emulator core);
- the opening movie, full screen;
- both speed-line animations over their scenes;
- a red colour fill over a scene, rotations and the transitions of the later
  chapters (`universal` rules, `rotate`), compared with what the scenario
  asks, at normal speed;
- a choice between two branches: captions centred in their buttons, then
  each branch followed to where they join again;
- the minigame chapter: both minigames skipped, the story went on;
- the ending, the credits and the return to the title screen; the extras
  the ending unlocks: picture gallery (a picture opened and paged), music
  player (a track played; the sound output was active, nothing was heard as
  the emulator had no sound), cutscene list;
- the settings screen: opened, a checkbox ticked and unticked, the pressed
  tint of the checkboxes;
- a manual save and loading it back to the right line;
- languages, as above.

**On the phone** (a foldable Android phone, Android 17, arm64): the game
was launched and no defect was noticed in the picture, the sound or the
subtitles. How far it went is not recorded. On 17 December the player
found the motion uneven; with the limit raised to 60 frames per second it
was much better, and measured at 60.0
([engine changes](../engine-changes.md#60-frames-per-second)). The app on
the phone was built before the engine commits of 15 December (a text
renderer correction and a comment, see
[engine changes](../engine-changes.md#text-renderer-alignment-and-font-size))
and of 17 December (60 by default; the limit was raised with a file).

**Not checked**: the whole story from start to finish, on any device; the
APK built from a fresh clone of this repository on 15 December, which has
not been run; the cutscene subtitles on the emulator after the text
renderer change (they are now centred and at the size the game asks; see
[engine changes](../engine-changes.md#text-renderer-alignment-and-font-size));
hover effects (mouse only); the four lines that have no French text in the
game's files (what is shown for them in French). The last correction of the
text renderer only concerns alignment values this game does not use and
vertical text; it has been compiled but not run.

## Known issues

- **Minigames skipped** (above).
- **Steam features off** (above).
- Not implemented, because this game cannot reach them: the parts of
  `PackinOne.dll` called `layerExRaster`, `process`, `proxyfs`, `shrinkCopy`
  and `systemEx`, and saving data packs. Every call the game makes to them is
  either checked first, inside an error handler, or in code the game never
  runs (a voice-clip mode with no interface and no caller, a mini player
  never created, a mosaic helper never called).
- The text renderer still reads a few style keys under other names than the
  original plugin (colours, line spacing, ruby sizes), so a game that sets
  them would not get them; for this game's cutscene subtitles the ignored
  values match the defaults.
- The game lists one cutscene that is in none of its archives, so it is
  missing on Windows too.
- The game's scripts log a few warnings with no visible effect (for example
  two layers missing from an English interface image, and a debug message of
  the sprite script when an outfit has no expression of its own).
- When several scene layers have exactly the same stacking keys, beyond about
  24 layers they may be drawn in another order than on Windows (sorting
  difference between C++ libraries); not seen in this game.
