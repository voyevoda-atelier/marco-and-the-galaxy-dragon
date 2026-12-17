# Getting started

How to go from this repository and your own copy of Marco & The Galaxy
Dragon to the game running on an Android phone.

> **The two minigames do not work in this version**: they are skipped and
> the story goes on. See [the game page](games/marco-and-the-galaxy-dragon.md#the-two-minigames).

There is no ready-made APK: you build the app yourself, once. The app needs
an arm64 device (only `arm64-v8a` is built) with Android 10 or later
(`minSdk` 29); it was tried on Android 17 only, on an emulator and on one
foldable phone. The app was only ever built on macOS (Apple silicon).

## What you need

- An Android phone (arm64, Android 10 or later) with about 9 GB free for the
  game files.
- A computer to build the app and prepare the files, with Python 3 and `adb`
  (Android platform tools), and a USB cable.
- Your own copy of the **Steam edition** of the game, installed on a PC
  ([Steam page](https://store.steampowered.com/app/1202540/)). This project
  provides no game file and does not say where to get one. Only Steam build
  6011021 was tried.

## 1. Build the app

Follow [Android: building](android.md#building). In short, from a clone of
this repository, with JDK 17, bison 3.8 or later, CMake 3.31.1 and vcpkg set
up:

```bash
source tools/port/android/android-env.sh   # macOS with Homebrew; see android.md otherwise
./platforms/android/gradlew -p ./platforms/android --console=plain \
  -Pkrkr2.androidAbis=arm64-v8a assembleMarcoDebug
```

The first build has vcpkg build about a hundred libraries and takes long.
The APK is
`platforms/android/out/android/app/outputs/apk/marco/debug/krkr2-marco-1.5.0-arm64-v8a.apk`.

## 2. Install it

Enable USB debugging on the phone, connect it, then:

```bash
adb install -r platforms/android/out/android/app/outputs/apk/marco/debug/krkr2-marco-1.5.0-arm64-v8a.apk
```

The app is called "Marco & The Galaxy Dragon".

## 3. Build the script patch

```bash
python3 tools/port/marco/make_patch2.py patch2.xp3
```

It writes `patch2.xp3` and prints its SHA-256, which should be
`618678ad4ab7807000e50b36de5b3643ec886ada1e080727c8f907e26c4c4507` (a
different checksum is possible with another zlib and does not matter). It
reads nothing from the game. Without it, the game's own script would try to
start the Windows minigames and stop with a script error at that chapter
(an earlier, incomplete stand-in failed there; running with no patch at all
was not tried).

## 4. Prepare the game folder on the computer

In one folder, flat:

- from the game's folder on the PC: the eleven archives `data.xp3`,
  `patch.xp3`, `bgimage.xp3`, `fgimage.xp3`, `evimage.xp3`, `evimage2.xp3`,
  `voice.xp3`, `video.xp3`, `video2.xp3`, `others.xp3`, `steam.xp3`, and the
  whole `plugin/` folder (54 files);
- `patch2.xp3` from step 3.

Not needed: `minigame/`, the archives' `.sig` files, `steam_api.dll`. The
folder tested also held `marco.exe` (never run); whether the game starts
without it was not tried. Your original files are not modified.

## 5. Copy it to the phone

The app looks for `/sdcard/MarcoGalaxyDragon/data.xp3`:

```bash
adb shell mkdir -p /sdcard/MarcoGalaxyDragon
adb push <your folder>/. /sdcard/MarcoGalaxyDragon/
```

About 8.8 GB; over USB this took a few minutes. Check that the sizes on the
phone match (`adb shell ls -l /sdcard/MarcoGalaxyDragon`).

## 6. First start

Open the app. It asks for access to all files: grant it on the system
screen that opens; the app restarts and starts the game. Grant it yourself
on the phone, not with a script.

The text language follows the phone's language if the game offers it
(Japanese, English, Chinese, French), English otherwise; only French and
English phones were tried. A phone set to traditional Chinese should start
in simplified Chinese. Change the language in the game's settings. With
French text the menus are in English, as on Windows.

## 7. Saves

Saves are written to `/sdcard/MarcoGalaxyDragon/savedata/`. To keep them,
copy that folder (`adb pull /sdcard/MarcoGalaxyDragon/savedata`). Make a
copy before reinstalling or updating the app with an APK signed by another
key (an update signed with another key requires uninstalling the app).

## Troubleshooting

Most rows below follow from how the game and the app are built; not all of
them were reproduced.

| What you see | What to check |
|---|---|
| The engine's file browser opens instead of the game | `data.xp3` is not in `/sdcard/MarcoGalaxyDragon/`, or file access was not granted (system settings, the app, "All files access"). |
| The game stops with an error at start-up | An archive or the `plugin/` folder is missing, or an archive is incomplete (compare sizes). |
| The game stops at the minigame chapter | `patch2.xp3` is missing from the folder. |
| No characters on screen | `fgimage.xp3` is missing or incomplete. |
| Cutscenes do not play | `video.xp3` or `video2.xp3` is missing or incomplete. |
| No achievements, no Steam Cloud | Expected: Steam features are not available on Android. |
| Text in the wrong language | Change it in the game's settings. |
| The phone gets too warm | Lower the frame rate: put a file named `Kirikiroid2Preference.xml` next to `data.xp3` (below) and restart the app. |

```xml
<?xml version="1.0" encoding="UTF-8"?>
<GlobalPreference>
    <Item key="fps_limit" value="30"/>
</GlobalPreference>
```

Problems not listed here: open an issue (see the README's "Requests and
feedback").
