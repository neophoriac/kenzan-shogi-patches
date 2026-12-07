# Changelog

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
