# Kenzan Shogi patches for RPCS3

RPCS3 patches for the Shogi minigame in *Ryu ga Gotoku Kenzan!* (BLJM60064). They work in memory only and never replace or redirect any game file.

![The Shogi board with by-type piece colors and grid lines](docs/board.jpg)

| Patch | What it does |
| --- | --- |
| **Shogi - Guide arrows, suggestion and settings** (1 of 2 and 2 of 2) | Press L3 during a match to open a settings menu. It switches by-type piece colors, grid lines, a last-move arrow, unlimited take backs, a move suggestion and a [Guided route](#guided-route) live, and holds the game's hidden match settings. An [optional engine add-on](#stronger-suggestions-with-the-optional-engine) makes the suggestion much stronger. |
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
6. Optional: for stronger move suggestions, add the [engine add-on](#stronger-suggestions-with-the-optional-engine).

## The settings menu

Press L3 (click the left stick) during a match. A small plate above Kiryu's reads "Settings" with the L3 button while the menu is closed. Up and down choose a row, left and right change it. The menu's button prompts use the game's own button icons.

- **Guide:** piece colors (By type or stock) and grid lines; the last-move arrow, teal after Kiryu's move and red after the CPU's; unlimited take backs, back to the first move, with Kiryu's plate reading "Take Back ∞"; and the move suggestion: press □ on your turn for a suggested move and its arrow. Kenzan's own engine searches at its strongest setting, depth 6. With the optional engine add-on, a **Suggestion engine** row picks YaneuraOu or Native CPU (Kenzan's engine). **Guided route** shows the Kenzan guide's winning moves; see below.
- **Debug:** the game's status display, opponent comments and wait before thinking. With opponent comments on, the CPU says a short line after its first move of a match and then whenever its mood changes.
- **Match setup:** Kiryu plays (who moves first), the AI, its level, resigning, style, blunder rate, Heian Shogi and the starting setup. These apply when ○ restarts the match. Until you pick another value, Kiryu plays shows who moved first in the current match.

Settings last until the game closes, also when you leave Shogi and come back.

### Guided route

The [Kenzan guide](https://neophoriac.github.io/kenzan-guide/) records winning routes for every ranked match and challenge, and for Chapter 10's story match against the Old Man. The patch holds the same routes. In those matches the Guide section has a **Guided route** switch; in other matches it stays hidden.

- **On the route:** on Kiryu's turn, rings and arrows mark the route's next moves, and the card above the board names the move. The game doesn't take a move off the route: the card reads "Play a highlighted move" instead.
- **Off the route:** the CPU sometimes plays a reply the guide never recorded. The card then reads "Off the route", and the move suggestion searches by itself every turn, with the engine add-on if it runs. Take Back steps back along the route.
- **Turning it on mid-match:** guidance starts at once if the moves so far follow the route. Otherwise the row reads "○ Restart match to begin"; press ○ to restart, or turn it off again.

## Stronger suggestions with the optional engine

A **shogi engine** is a program that plays shogi: it reads ahead through the possible moves and replies, and picks the move that leads to the best position. The CPU you play against in Kenzan is the game's own engine. Without anything else installed, the move suggestion (□) uses that engine at its strongest setting, searching to depth 6.

**The add-on.** `kenzan-shogi-engine.zip`, in each release, lets the suggestion ask [YaneuraOu](https://github.com/yaneurao/YaneuraOu) instead: a free, open-source engine and one of the strongest shogi programs today. It judges positions with a neural network (here the small TsuyouraOu 11 Mini evaluation) and gets 3 seconds for each suggestion. In our tests it reached depth 19 to 43 in that time. Its suggestions are much stronger than Kenzan's own, which helps most when you want to learn the best move rather than a plausible one.

**It is optional.** The patch works fully without it, and □ then uses Kenzan's engine as before. With the add-on installed, the settings menu can still switch back to Kenzan's engine.

| | Kenzan's engine (built in) | YaneuraOu (add-on) |
| --- | --- | --- |
| Install | Nothing extra | Copy `version.dll` and a `plugins` folder into RPCS3's folder |
| Strength | The game's CPU at its strongest setting, depth 6 | A modern engine with a neural network; depth 19 to 43 in 3 s in our tests |
| Runs on | Wherever RPCS3 runs | Windows 10 or 11, 64-bit, with an AVX2 CPU |
| Challenge 4 | Yes | No: captured pieces are discarded there, which YaneuraOu can't play, so □ uses Kenzan's engine |

### Requirements

- Windows 10 or 11, 64-bit.
- A CPU with AVX2 and BMI2: most Intel CPUs from 2013 (Haswell) on and most AMD CPUs from 2015 on. Without them YaneuraOu can't run, and □ keeps using Kenzan's engine.
- This patch, release 1.2.0 or later, with both parts ticked.
- About 300 MB of free memory while the engine runs.

### Install the add-on

1. Close RPCS3.
2. Download `kenzan-shogi-engine.zip` from the [latest release](../../releases/latest).
3. Copy `version.dll` and the `plugins` folder from the zip into RPCS3's folder, the one that holds `rpcs3.exe`. If Windows asks, merge the folders.
4. Start Kenzan and a Shogi match, then press L3. Below Move suggestion, a Suggestion engine row reads YaneuraOu. The row shows while the add-on runs, the move suggestion is on and the match has standard rules.
5. Press □ on your turn. The card shows `Depth N・P%` for about 3 seconds, then the move and its teal arrow. YaneuraOu starts at the first □ and ends when you stop the game, so it holds no memory while you do something else in RPCS3. The next game's first □ starts it again, which adds about 0.3 seconds.

If the engine fails or stops answering, that suggestion falls back to Kenzan's engine. Threads, hash size, think time and the log are set in `plugins\kenzan-shogi-engine.ini`; the zip's `kenzan-shogi-engine-README.txt` explains them.

To uninstall, close RPCS3 and delete `version.dll`, `plugins\kenzan-shogi-engine.asi`, `plugins\kenzan-shogi-engine.ini`, `plugins\kenzan-shogi-engine.log` and the `plugins\kenzan-shogi-engine` folder. The patch keeps working with Kenzan's engine.

### What it installs, and safety

- `version.dll` is [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader), an open-source mod loader. RPCS3 loads it from its own folder at start-up, and it loads `plugins\kenzan-shogi-engine.asi`, this project's plugin. It loads every `.asi` file in RPCS3's folder and its `scripts` and `plugins` folders, so add only plugins you trust.
- The plugin and the patch talk through a small mailbox in the game's memory. On □ the plugin reads the board and the match's moves, asks YaneuraOu and writes the move back. YaneuraOu runs on your PC as a separate, hidden process at below-normal priority, from the first □ until the game stops.
- Nothing uses the network, and no game or RPCS3 file is changed.
- The files are not code-signed, so some antivirus programs may warn about `version.dll`. Each release lists every file's SHA-256 hash in `SHA256SUMS.txt`, and all the sources are public: the plugin and build scripts in [`external-engine`](external-engine/README.md), and YaneuraOu's exact source in the release.
- RPCS3 doesn't support plugins. Before reporting a problem to RPCS3, remove `version.dll` and check that it still happens.

## How they work

The patches are RPCS3 code caves. Each one recognizes its target in memory and only then changes it.

- **By type piece colors** hooks the game's texture upload at `0x5d2c8c`. It runs only when the upload matches the stock Shogi piece texture: a 512×512 surface with one mip and eight known texture words. It then recolors the wood in that texture as it loads. Every other texture upload returns within a few instructions. A recolored texture no longer matches, so loading it again changes nothing.
- **Board grid lines** hooks the model loader at `0x58e8b0`. The board model already contains a grid, but in the stock game it sits about 0.0001 above the board surface and never appears. The patch first checks that every grid vertex has its stock value. It then raises the grid to 0.003 above the board, narrows the lines from 0.006 to 0.0027 wide, and gives them the wood beneath them, darkened. A rewritten board no longer matches, so loading it again changes nothing.
- **Guide arrows, suggestion and settings** has two parts, because RPCS3 needs one entry per patched file. Part 1 of 2, in the main program, hooks the same two places as the separate patches, keeps the stock and changed piece texture and grid in a reserved block (`0x0f0c0000`), and copies either one into place when a menu switch changes. The same block keeps the Guide settings between Shogi visits. Part 1 also points the CPU's top comment line at corrected text, which part 2 writes into the block. Part 2 of 2, in the Shogi module, adds the menu and its drawing, the Settings plate, the arrows, the suggestion search and a full-match move record for take backs. Its Guided route tracker holds the guide's routes and, every frame, checks the match's move record against them; a check after Kiryu's move refuses moves off the route while Guided route is on. It also writes the mailbox at `0x0f0c0040` that the optional engine plugin answers through; without the plugin, nothing reads it. [external-engine](external-engine/README.md) explains the plugin's side.

## Compatibility

- **Hook conflicts.** Do not enable the settings patch together with the separate By type piece colors or Board grid lines patches: they hook the same words. Another patch that hooks `0x5d2c8c` or `0x58e8b0` in the same game version would conflict with these patches.
- **Test combinations.** The patches have not been tested with other visual patches.
- **Grid edge lines.** The grid includes the board's two outer lines on each side, as the game's own model does.

## License

The patches and this repository are released under the [MIT License](LICENSE), except [`external-engine/engine/yaneuraou-kenzan.patch`](external-engine/engine/yaneuraou-kenzan.patch), which changes YaneuraOu and is GPL-3.0 like it. *Ryu ga Gotoku Kenzan!* and its assets belong to their owners. This repository contains no game files.

The engine add-on, `kenzan-shogi-engine.zip`, also contains other projects' work under their own licenses, included in the zip: [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader) (MIT, ThirteenAG), [YaneuraOu](https://github.com/yaneurao/YaneuraOu) (GPL-3.0, yaneurao and contributors; each release attaches the complete source it was built from) and the TsuyouraOu 11 Mini evaluation (MIT, the YaneuraOu project).
