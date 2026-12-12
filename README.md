# Chess Studio

Fast local desktop chess analysis, training, and play tool written in C++20 with an embedded Win32 WebView2 UI. Compiles into a single standalone Windows executable with zero third-party runtime frameworks.

## Highlights

- **Single Standalone Binary:** Embeds the UI, `3,865` ECO openings, endgame drills, and `maia-1500.pb.gz` weights into `build\ChessStudio.exe`.
- **Multi-Engine Workspace:** Load, unload, or pit UCI engines against each other (`Stockfish`, `Caissa`, `Obsidian`, `Berserk`, `Lc0 + Maia`, or drop/link any local `.exe` / `.pb.gz`). Downloaded engines stay strictly local under `engines/` (never committed to Git).
- **Analysis Board & Coach Commentary:** Live 1–10 MultiPV lines with tactical motif tags (`Royal Fork`, `Pin`, `Sacrifice`, `Mate in N`), move classifications (`!!`, `!`, `★`, `✓`, `?!`, `?`, `??`), Win% graph, and toggleable Coach / Roast / Plain commentary (`Sir Blunder-a-Lot`).
- **My Games Database & Trainer:** Incremental Chess.com archive sync (`2025-01-01+`), opponent country map, batch background analysis, **Personal Opening Tree** (`W/D/L` per move), and **Mistakes Trainer** built from your own blunders.
- **Play & Practice:** Me vs Engine with time controls, clocks + increments, premoves, right-click arrows, captured material diff, Web Audio move effects, and endgame drills.

## Build (Windows / MinGW-w64)

```bat
build.bat
```

Outputs `build\ChessStudio.exe` (standalone single-file build) and runs the core test build:

```bat
build\test_chess.exe
```

## Android

The same C++ core (`src/`), web UI (`web/`) and data (`data/`) also build into an Android app. Open the `android/` folder in Android Studio, or run `android/gradlew assembleDebug`. See [android/README.md](android/README.md).
