# Decisions

The choices made while porting Marco & The Galaxy Dragon, one per entry:
context, options that were considered, the choice, why, and what follows
from it. Where the record does not say which alternatives were weighed, the
entry says so. Decisions common to the engine (krkr2 rather than another
engine, one app per game, the player's files on shared storage, no keys in
the code…) are in the
[Fate repository](https://github.com/voyevoda-atelier/fate-stay-night-hollow-ataraxia/blob/main/docs/port/decisions.md)
and apply here too.

## Port the existing engine

- **Context**: a feasibility study of the game (December 2026) looked at its
  executable, archives, scripts and plugins.
- **Options**: the study sorted games into three paths: an existing free
  engine; a proprietary engine to reimplement; Unity or Unreal games. Which
  engines other than krkr2 were weighed for this game is not recorded.
- **Choice**: the first path, on the krkr2 fork already used for the Fate
  games.
- **Why**: on a first try krkr2 opened the game's archives and ran more than a
  hundred of its compiled scripts unchanged before stopping on a Windows
  dialog class; what was missing were plugins, start-up options and two
  video defects, not an engine (see [the engine](engine.md#the-first-try)).
- **Consequences**: every addition is an engine plugin or fix, most of them
  useful to other Kirikiri Z games; the game's own files are used unchanged.

## One repository per game, built on the Fate port

- **Context**: the work for this game was done on a branch of the same fork
  as the Fate games, and each published project is named after its game.
- **Options**: a branch of the Fate repository; a new repository holding only
  the changes; a new repository built on the Fate repository's history.
- **Choice**: this repository, which starts from the published history of
  the Fate repository and adds this game's commits.
- **Why**: one project per game, as the projects are presented to players;
  the shared history keeps every engine change traceable to the commit that
  made it.
- **Consequences**: the Fate flavors, their tools and their launcher icons
  are still in the tree; their documentation is not repeated
  here but linked.

## Minigames: skipped in this version, adapted in a later one

- **Context**: the story starts two minigames, Unity programs for Windows
  run as separate processes with an encrypted argument and shown in a child
  window. The story does not use their result.
- **Options**: for this version, a fake `Process` class (tried: the game's
  argument encryption still failed) or taking over the tag that starts them
  in a script patch. For the minigames themselves: rebuild them for Android
  from the shipped programs (Mono builds, readable code), or rewrite them;
  either way the result has to be handed back to the engine.
- **Choice**: a first version without the minigames, with a provisional
  skip in a script patch; adapting them stays planned for a later version.
- **Why**: the author accepted a first version without the minigames to keep
  it simple; no technical reason to give them up is known, so they are
  deferred, not dropped.
- **Consequences**: the warning at the top of the README; the skip is in
  `tools/port/marco/patch2/execunityapp.tjs`.

## Ship the script patch as source, with its builder

- **Context**: the skip lives in `patch2.xp3`, an archive the game mounts
  after its own patch.
- **Options**: commit the archive; commit the script and a builder.
- **Choice**: the script (written for this port, it contains nothing from
  the game) and `tools/port/marco/make_patch2.py`, which gives the same bytes
  as the archive used in the tests.
- **Why**: the script can be read and reviewed; the player builds the archive
  once.
- **Consequences**: one more step for the player (one command).

## Language: nothing to develop

- **Context**: the Steam edition has French text and subtitles, but no French
  interface.
- **Options**: force a language in the app or in the script patch, or leave
  the game's own choice.
- **Choice**: no development; the player picks the language in the game's
  settings. The only related change makes `getLangName` answer like the
  Windows plugin, so that the first start follows the system's language.
- **Why**: when the game already has the language, there is nothing to add.
- **Consequences**: with French text, the menus are in English, as on
  Windows.

## Steam stays off

- **Context**: the game's scripts link their Steam plugin (achievements,
  Steam Cloud) only when the executable passes them a Steam option.
- **Options**: not recorded beyond leaving the option out.
- **Choice**: the app supplies every built-in option of the executable
  except the Steam one.
- **Why**: Steam and its Windows plugin do not exist on Android; without the
  option the scripts skip them with no error.
- **Consequences**: no achievements and no cloud saves; saves stay in the
  game's folder on the phone.

## Implement only the plugin functions the game reaches

- **Context**: `PackinOne.dll` bundles fourteen plugins; five of them
  (`layerExRaster`, `process`, `proxyfs`, `shrinkCopy`, `systemEx`) and the
  saving side of data packs are not in krkr2.
- **Options**: implement them all, or check which calls the game can reach.
- **Choice**: implement what is reached. Every call to the missing functions
  was traced in the game's scripts: each is checked first, inside an error
  handler, or in code the game never runs.
- **Why**: no visible effect for the player, and less untested code.
- **Consequences**: another KAGEX game may need them.

## 60 frames per second for this game

- **Context**: the Fate port runs at 30 frames per second to keep the phone
  cool. In this game the player found the motion uneven and tiring.
- **Options**: pace the 30 frames per second limit on the display; or run at
  60, where the limiter is not used.
- **Choice**: 60 by default, for this flavor only.
- **Why**: it needs no change to the rendering loop shared with the Fate
  games, and the player confirmed the result on the phone.
- **Consequences**: more work for the processor (up to about 1.25 cores seen
  while playing). The limit can be lowered again with a file, see
  [getting started](getting-started.md#troubleshooting).

## The launcher icon uses the game's title logo

- **Context**: each app is a launcher for one game. The rule of this project
  is to publish no game content; the Fate port made the games' title logos
  its single exception.
- **Options**: upstream's krkr2 icon; a neutral icon; layouts of the game's
  English title logo. Several layouts were shown to the author.
- **Choice**: the title logo on three lines on a white background, chosen by
  the author, as the single exception to the no-game-content rule, like the
  Fate icons kept in this tree. No illustration, character art or screenshot
  is included.
- **Why**: the logo is what identifies the game on a phone's home screen.
- **Consequences**: the logo belongs to the game's rights holders and is used
  only to identify the game; this project claims no right over it and will
  replace it with a neutral icon if they ask (see "Requests and feedback" in
  the README). The script that made the icon is not included.
