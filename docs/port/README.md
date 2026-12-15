# Marco & The Galaxy Dragon port: documentation

This folder explains what was done to make the Steam edition of Marco & The
Galaxy Dragon, a visual novel by TOKYOTOON
([VNDB v26902](https://vndb.org/v26902),
[Steam](https://store.steampowered.com/app/1202540/)), playable on a phone,
and why. It is written for players who want to install the game, for people
who want to port another Kirikiri Z game, and for anyone curious about how
the game works. The rest of `docs/` belongs to the upstream engine project
and is written in Chinese.

The project is an unofficial fan project. Its current tree contains no game
files: every page assumes you have your own copy of the game. The launcher
icons are the exception: the Marco & The Galaxy Dragon icon is made from the
game's title logo, and the Fate icons inherited from the port this repository
is built on from those games' logos
([decisions](decisions.md#the-launcher-icon-uses-the-games-title-logo)).

## Status

| Game | Edition | Status |
|---|---|---|
| Marco & The Galaxy Dragon | Steam (tested with build 6011021) | The story plays on Android; **the two minigames are skipped** in this version and planned for a later one |

**Platforms:** Android (checked on an emulator set up like a foldable phone,
then launched on that phone, Android 17, arm64; not yet played from start
to finish). iOS has not been attempted. What was checked is listed on
[the game page](games/marco-and-the-galaxy-dragon.md#what-was-checked).

## Pages

- [Getting started](getting-started.md): from this repository and your own
  copy of the game to the game running on a phone, step by step.
- [The game](games/marco-and-the-galaxy-dragon.md): how it is built, the
  files to provide, the script patch, the minigames, languages, saves,
  Steam, what was checked, known issues.
- [The engine](engine.md): what Kirikiri is, the first try, the sprites'
  data packs, the video defects, what each of the game's plugins does.
- [Engine changes](engine-changes.md): one chapter per change, with the
  symptom, the cause, the fix, the files and the commits.
- [Decisions](decisions.md): the choices made along the way, with their
  reasons and consequences.
- [Android](android.md): building the APK, where the app looks for the
  game.

The work this port is built on (krkr2 on Android, twenty earlier engine
changes, the Fate/stay night and Fate/hollow ataraxia apps) is documented in
the [Fate repository](https://github.com/voyevoda-atelier/fate-stay-night-hollow-ataraxia/blob/main/docs/port/README.md).
