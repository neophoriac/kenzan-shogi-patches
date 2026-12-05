# Kenzan Shogi patches for RPCS3

These two RPCS3 patches are for the Shogi minigame in *Ryu ga Gotoku Kenzan!* (BLJM60064). Both work in memory only and never replace or redirect any game file.

![The Shogi board with both patches enabled](docs/board.jpg)

| Patch | What it does |
| --- | --- |
| **Shogi - By type piece colors** | Gives each piece type its own wood color, so pawns, lances, knights, silvers, golds, bishops, rooks and kings are easy to tell apart. The ink and the white marks stay close to their stock colors. |
| **Shogi - Board grid lines** | Draws thin dark-brown grid lines on the board. |

The patches are independent. Enable either one or both.

## Supported game versions

| Game version | RPCS3 PPU hash | Status |
| --- | --- | --- |
| English translation patch 16 | `PPU-8ebf5df2793c2a38c8ac4a2538d003c326d554a1` | Tested in game |
| Japanese original | `PPU-fc24101547eff0f4307d4f70a0cb76329f11a525` | Checked offline; not yet tested in game |

RPCS3 applies a patch only to the game version it is listed under. Other versions, including earlier English translation patches, are not supported.

## Install

1. Download `kenzan_shogi_patches.yml` from the [latest release](../../releases/latest).
2. In RPCS3, open **Manage → Game Patches**.
3. Drag the file onto the Game Patches window and confirm the import.
4. Under *Ryu ga Gotoku Kenzan!*, tick the patches you want, then save.
5. Restart Kenzan. Patches are applied when the game starts.

## How they work

Both patches are RPCS3 `calloc` code caves. Each one recognizes its target in memory and only then changes it.

- **By type piece colors** hooks the game's texture upload at `0x5d2c8c`. It runs only when the upload matches the stock Shogi piece texture: a 512×512 surface with one mip and eight known texture words. It then recolors the wood in that texture as it loads. Every other texture upload returns within a few instructions. A recolored texture no longer matches, so loading it again changes nothing.
- **Board grid lines** hooks the model loader at `0x58e8b0`. The board model already contains a grid, but in the stock game it sits about 0.0001 above the board surface and never appears. The patch first checks that every grid vertex has its stock value. It then raises the grid to 0.003 above the board, narrows the lines from 0.006 to 0.0027 wide, and gives them the wood beneath them, darkened. A rewritten board no longer matches, so loading it again changes nothing.

## Compatibility

- **Hook conflicts.** Another patch that hooks `0x5d2c8c` or `0x58e8b0` in the same game version would conflict with these patches.
- **Test combinations.** On English translation patch 16, the two patches were tested together. They have not been tested with other visual patches.
- **Grid edge lines.** The grid includes the board's two outer lines on each side, as the game's own model does.

## License

The patches and this repository are released under the [MIT License](LICENSE). *Ryu ga Gotoku Kenzan!* and its assets belong to their owners. This repository contains no game files.
