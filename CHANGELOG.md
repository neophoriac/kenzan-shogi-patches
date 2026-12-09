# Changelog

## 1.4.0

- **Shogi - Guide arrows, suggestion and settings** 1.3 (both parts):
  - **Guided route:** a new switch in the menu's Guide section, after Move suggestion. It shows in every ranked match and challenge, and in Chapter 10's story match against the Old Man: the matches the [Kenzan guide](https://neophoriac.github.io/kenzan-guide/) has winning routes for. Turn it on and, on Kiryu's turn, the board rings and arrows the route's next moves, and the card above the board names the move.
  - A move off the route isn't taken: the card reads "Play a highlighted move" instead.
  - If the CPU plays a reply the guide never recorded, the card reads "Off the route" and the move suggestion searches by itself every turn. Take Back steps back along the route.
  - Turning it on once the moves have left the route needs a restart: the row reads "○ Restart match to begin".
  - The route data makes the patch file about 3.4 MB.
  - The main program's part (1 of 2) only has new notes. Re-import the patch file and keep both parts ticked.
- **Engine add-on:** unchanged at 1.2.1. This release attaches the same `kenzan-shogi-engine.zip`.

## 1.3.0

- **Shogi - Guide arrows, suggestion and settings** 1.2 (both parts):
  - **Opponent comments:** with this Debug setting on, the CPU says a line after its first move of a match, then only when its mood changes. Its mood follows its own score, in the game's five ranges from losing badly to well ahead. In 1.2.x the game showed one on about 1 CPU move in 10, at random, repeating the same line while the mood held.
  - **Opponent comments** now stays on between matches, like the other settings. In 1.2.x every new match switched it off.
  - **The CPU's top line,** said when it's well ahead, now reads "You've got a long way to go." English translation patch 16 has "This ain't over yet...", a mistranslation of the Japanese taunt まだまだやな. This is the only change to the main program's part (1 of 2).
  - **Kiryu plays** now shows who moved first in the current match. In 1.2.x it showed "First" whenever it was Kiryu's turn, and changing it swapped whose turn it was at once. Left and right now only pick a value for the next ○ restart, and a plain ○ restart keeps who moved first. The status display shows the same value.
  - Re-import the patch file and keep both parts ticked.
- **Engine add-on:** unchanged at 1.2.1. This release attaches the same `kenzan-shogi-engine.zip`.

## 1.2.1

- **Engine add-on** 1.2.1: YaneuraOu now ends when you stop the game. In 1.2.0 it stayed loaded, idle but holding about 260 to 300 MB of memory, until RPCS3 closed. The next game's first □ starts it again, which adds about 0.3 seconds. Only `kenzan-shogi-engine.zip` changed; the patch file is the same as in 1.2.0, so there is nothing to re-import.

## 1.2.0

- **Optional engine add-on:** new download, `kenzan-shogi-engine.zip`, for Windows. It lets the move suggestion ask YaneuraOu, a much stronger, open-source shogi engine, for 3 seconds a move. The patch works without it. See [Stronger suggestions with the optional engine](README.md#stronger-suggestions-with-the-optional-engine).
- **Shogi - Guide arrows, suggestion and settings** 1.1 (both parts):
  - The suggestion always searches at Kenzan's strongest setting (depth 6). The Suggestion difficulty row is gone.
  - With the add-on running, a Suggestion engine row picks YaneuraOu or Native CPU (Kenzan's engine). Without it, the row never shows, and the patch behaves as before.
  - The last-move arrow, unlimited take backs and move suggestion settings now last until the game closes. In 1.1.1 they went back to their defaults whenever Shogi loaded again.
  - A small plate above Kiryu's reads "Settings" with the L3 button while the menu is closed.
  - The menu's button prompts use the game's own button icons.
  - Re-import the patch file and keep both parts ticked. The main program's part (1 of 2) has no code changes.

## 1.1.1

- **Shogi - Guide arrows, suggestion and settings**: its two entries are now named "(1 of 2)" for the main program and "(2 of 2)" for the Shogi module, so the Game Patches window shows that you need both. In 1.1.0 they shared one name, and RPCS3 added a file code to each. The patch code is unchanged. If you imported 1.1.0, remove its two entries (right-click, Remove Patch) after importing this one.

## 1.1.0

- **Shogi - Guide arrows, suggestion and settings** 1.0: new. Press L3 during a match to open a settings menu that switches by-type piece colors, grid lines, a last-move arrow, unlimited take backs and a move suggestion live, and holds the game's hidden match settings. English translation patch 16 only; tick both of its entries.
- **Shogi - By type piece colors** and **Shogi - Board grid lines** are unchanged. Do not enable them together with the settings patch.
- **Download:** the patch file is now `kenzan_shogi_patch.yml`, because RPCS3's Game Patches window only accepts a dropped file whose name ends in `patch.yml`.

## 1.0.0

First release.

- **Shogi - By type piece colors** 1.0: colors the playable Shogi piece faces by type.
- **Shogi - Board grid lines** 1.0: shows thin grid lines on the Shogi board.
- **Game versions:** both patches are listed for English translation patch 16 and the Japanese original, and were tested in game on both.
