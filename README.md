# Kenzan Shogi patches for RPCS3

RPCS3 patches for the Shogi minigame in *Ryu ga Gotoku Kenzan!* (BLJM60064). They work in memory only and never replace or redirect any game file.

![The Shogi board with by-type piece colors and grid lines](docs/board.jpg)

| Patch | What it does |
| --- | --- |
| **Shogi - Guide arrows, suggestion and settings** (1 of 2 and 2 of 2) | Press L3 during a match to open a settings menu. It switches by-type piece colors, grid lines, a last-move arrow, unlimited take backs and a move suggestion live, and holds the game's hidden match settings. |
| **Shogi - By type piece colors** | Gives each piece type its own wood color, so pawns, lances, knights, silvers, golds, bishops, rooks and kings are easy to tell apart. |
| **Shogi - Board grid lines** | Draws thin dark-brown grid lines on the board. |

The settings patch already includes the piece colors and grid lines, so use it on its own. The two separate patches are for the Japanese original, or for the board changes without the menu; enable either or both.

## Supported game versions

| Game version | RPCS3 hashes | Settings patch | Separate patches |
| --- | --- | --- | --- |
| English translation patch 16 | `PPU-8ebf5df2793c2a38c8ac4a2538d003c326d554a1`, Shogi module `PRX-hcwkop8vL1Hgbu1xbrkGggHY6gUh-0` | Tested in game | Tested in game |
| Japanese original | `PPU-fc24101547eff0f4307d4f70a0cb76329f11a525` | Not supported | Tested in game |

RPCS3 applies a patch only to the game version it is listed under. Other versions, including earlier English translation patches, are not supported.

## Install

1. Download `kenzan_shogi_patch.yml` from the [latest release](../../releases/latest).
2. In RPCS3, open **Manage → Game Patches**.
3. Drag the file onto the Game Patches window and choose **Import**. RPCS3 only accepts a file whose name ends in `patch.yml`, so if your browser saved it as `kenzan_shogi_patch (1).yml`, rename it first. Copying the file into RPCS3's `patches` folder doesn't install it.
4. Under *Ryu ga Gotoku Kenzan!*, tick the patches you want, then save. The settings patch has two parts, (1 of 2) for the main program and (2 of 2) for the Shogi module. Tick both.
5. Restart Kenzan. Patches are applied when the game starts.

## The settings menu

Press L3 (click the left stick) during a match. Up and down choose a row, left and right change it.

- **Guide:** piece colors (By type or stock) and grid lines; the last-move arrow, teal after Kiryu's move and red after the CPU's; unlimited take backs, back to the first move, with Kiryu's plate reading "Take Back ∞"; and the move suggestion: press □ on your turn and Kenzan's own engine suggests a move at difficulty 1 to 6.
- **Debug:** the game's status display, opponent comments and wait before thinking.
- **Match setup:** who moves first, the AI, its level, resigning, style, blunder rate, Heian Shogi and the starting setup. These apply when ○ restarts the match.

Settings last until the game closes.

## How they work

The patches are RPCS3 code caves. Each one recognizes its target in memory and only then changes it.

- **By type piece colors** hooks the game's texture upload at `0x5d2c8c`. It runs only when the upload matches the stock Shogi piece texture: a 512×512 surface with one mip and eight known texture words. It then recolors the wood in that texture as it loads. Every other texture upload returns within a few instructions. A recolored texture no longer matches, so loading it again changes nothing.
- **Board grid lines** hooks the model loader at `0x58e8b0`. The board model already contains a grid, but in the stock game it sits about 0.0001 above the board surface and never appears. The patch first checks that every grid vertex has its stock value. It then raises the grid to 0.003 above the board, narrows the lines from 0.006 to 0.0027 wide, and gives them the wood beneath them, darkened. A rewritten board no longer matches, so loading it again changes nothing.
- **Guide arrows, suggestion and settings** has two parts, because RPCS3 needs one entry per patched file. Part 1 of 2, in the main program, hooks the same two places as the separate patches, keeps the stock and changed piece texture and grid in a reserved block (`0x0f0c0000`), and copies either one into place when a menu switch changes. Part 2 of 2, in the Shogi module, adds the menu and its drawing, the arrows, the suggestion search and a full-match move record for take backs.

## Compatibility

- **Hook conflicts.** Do not enable the settings patch together with the separate By type piece colors or Board grid lines patches: they hook the same words. Another patch that hooks `0x5d2c8c` or `0x58e8b0` in the same game version would conflict with these patches.
- **Test combinations.** The patches have not been tested with other visual patches.
- **Grid edge lines.** The grid includes the board's two outer lines on each side, as the game's own model does.

## License

The patches and this repository are released under the [MIT License](LICENSE). *Ryu ga Gotoku Kenzan!* and its assets belong to their owners. This repository contains no game files.
