# Kenzan Shogi engine: source

This folder holds the source of the optional add-on in `kenzan-shogi-engine.zip`, which lets the settings patch's move suggestion ask the YaneuraOu shogi engine. For what the add-on does and how to install it, see [Stronger suggestions with the optional engine](../README.md#stronger-suggestions-with-the-optional-engine).

| Path | What it is | License |
| --- | --- | --- |
| [`plugin/`](plugin) | The plugin, `kenzan-shogi-engine.asi` (C++17, MSVC, static CRT), with its tests and build script | MIT |
| [`engine/build-engine.cmd`](engine/build-engine.cmd) | Builds YaneuraOu as `YaneuraOu-kenzan.exe` | MIT |
| [`engine/yaneuraou-kenzan.patch`](engine/yaneuraou-kenzan.patch) | The one change to YaneuraOu | GPL-3.0, as YaneuraOu |

Each release with the add-on also attaches the complete YaneuraOu source it was built from, with the patch applied (`YaneuraOu-<commit>-kenzan-source.zip`).

## How the plugin works

1. **Loading.** [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader) (MIT) is named `version.dll`, a DLL that `rpcs3.exe` imports, so Windows loads it from RPCS3's folder. It then loads `plugins\kenzan-shogi-engine.asi`. The plugin's `DllMain` only starts a worker thread.
2. **Guest memory.** The worker finds the 8 GiB block in which RPCS3 keeps the PS3's memory and its always-writable mirror ([`guest_memory.h`](plugin/src/guest_memory.h)). Every read and write goes through `ReadProcessMemory` and `WriteProcessMemory`, so a page that RPCS3 unmaps fails cleanly.
3. **Mailbox.** Part 1 of 2 of the patch reserves a block at guest address `0x0f0c0000`. Part 2 of 2 writes a mailbox at `0x0f0c0040` once a Shogi match loads ([`mailbox.h`](plugin/src/mailbox.h) has its layout). The plugin attaches, then counts a heartbeat up about every 100 ms. The patch shows the Suggestion engine row and asks the plugin only while that heartbeat moves.
4. **A suggestion.** On □ the patch writes the board's address, the match's moves and a request serial. The plugin reads Kenzan's board, rebuilds the match as a USI position (`position sfen … moves …`) and sends `go movetime` with the think time ([`kenzan_board.h`](plugin/src/kenzan_board.h), [`engine_service.h`](plugin/src/engine_service.h)). While YaneuraOu searches, the plugin writes the depth and time used, which the card shows as `Depth N・P%`. It then writes the best move as Kenzan's own move record. A stop request or a newer serial ends the search, and the plugin discards any answer that is no longer wanted.
5. **The engine process.** YaneuraOu starts at the first request, not with RPCS3. It runs hidden, at below-normal priority, inside a Windows Job object that ends it if RPCS3 closes, even after a crash ([`usi_engine.h`](plugin/src/usi_engine.h)). When the game stops, the mailbox goes away; the plugin then detaches and ends the engine (`quit`, then the process ends after a second if it is still there), so YaneuraOu holds no memory while RPCS3 stays open. The next game's first request starts it again. The USI options are `Threads`, `USI_Hash` (both from the settings file), `FV_SCALE 24`, `BookFile no_book`, `EnteringKingRule NoEnteringKing`, `USI_Ponder false` and `PvInterval 100`.
6. **Fallback.** If the engine fails to start, crashes or reports an error, the plugin reports an error and the patch runs Kenzan's own search for that suggestion. If the plugin's heartbeat stops, the patch does the same.

The plugin never opens a network connection and never writes a file other than its log.

## Building

You need Windows x64, Visual Studio 2022 Community with the C++ desktop workload (both scripts call its `vcvars64.bat` at the default install path), Git, and Python 3 for YaneuraOu's build tool. The engine needs a CPU with AVX2 and BMI2.

**Engine.** From `external-engine\engine`:

```
git clone https://github.com/yaneurao/YaneuraOu.git
git -C YaneuraOu checkout 4be7acc9a6011c8499a1dc6fbeeac202ae16c3de
git -C YaneuraOu apply ..\yaneuraou-kenzan.patch
build-engine.cmd
```

This builds `out\YaneuraOu-kenzan.exe`: the SFNN edition (architecture `SFNN_ka2_4096_8_64_progress8`), AVX2 + BMI2, `FOR_TOURNAMENT`, static CRT. It mirrors the source list and defines of YaneuraOu's Makefile; only the compiler differs. Then put the evaluation, TsuyouraOu 11 Mini (`nn.bin` and `progress.bin`, MIT), in `out\eval\`. The release zip has them in `plugins\kenzan-shogi-engine\eval\`.

**Plugin.** From `external-engine\plugin`:

```
build.cmd test
```

This builds `out\kenzan-shogi-engine.asi` and runs the unit tests, which use fake guest memory and a fake USI engine. If `..\engine\out\YaneuraOu-kenzan.exe` exists, it then runs the end-to-end check: it loads the real `.asi` into a test process that reserves memory where RPCS3 does, plays the patch's side of the mailbox and asks the real engine. `build.cmd` without `test` only builds.

**Install your build.** Put `version.dll` (Ultimate ASI Loader x64) next to `rpcs3.exe`, `kenzan-shogi-engine.asi` in `plugins\`, and the engine with its `eval\` folder in `plugins\kenzan-shogi-engine\`.
