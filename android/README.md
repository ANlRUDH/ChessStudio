# Chess Studio for Android

The Android app is built from **the same code as the Windows app**:

| Part | Windows build | Android build |
|---|---|---|
| Chess core, openings, analysis, commentary (`src/*.cpp`) | compiled with MinGW | same files, compiled with the Android NDK |
| Local HTTP + WebSocket server (`src/server.cpp`) | Winsock | same file, POSIX sockets (`#ifdef`) |
| UCI engine processes (`src/uci.cpp`) | `CreateProcess` + pipes | same file, `fork`/`exec` + pipes |
| Engine downloads, Chess.com sync (`src/downloader.cpp`) | `curl.exe`, PowerShell unzip | same file, Java `HttpURLConnection` + built-in zip/tar reader (`src/archive.cpp`) |
| UI (`web/index.html`, `app.js`, `board.js`, `styles.css`) | WebView2 window (`src/webview_host.cpp`) | unchanged files in an Android `WebView` (`MainActivity.java`) |
| Data (`data/openings`, `endgames.json`, `maia-1500.pb.gz`) | embedded in the .exe | packaged as APK assets |
| Startup (`src/main.cpp`) | Win32 `main` | `app/src/main/cpp/android_main.cpp` (same sequence) |

The Windows code paths are unchanged: the Android/POSIX code sits in `#else` branches next to them. One bug fix in shared code also affects Windows: *Analyze Unanalyzed* reported 0 queued games because the count was read after the queue had been moved into the worker thread.

## Build

**Android Studio:** *File → Open…* and pick this `android/` folder (keep it inside the repository, the build reads `../src`, `../web` and `../data`). Let Studio install what the sync asks for (SDK 36, NDK 28.2.13676358, CMake 3.22.1), then *Run*.

**Command line** (JDK 17+ and the Android SDK; set `ANDROID_HOME` or `sdk.dir` in `local.properties`):

```bash
cd android
./gradlew assembleDebug          # Windows: gradlew.bat assembleDebug
adb install -r app/build/outputs/apk/debug/app-debug.apk
```

The first build needs internet: Gradle downloads its dependencies and the official Stockfish Android build from GitHub (see below).

**GitHub Actions:** `.github/workflows/android.yml` runs the core unit tests and builds the APK on every push; download it from the run's *Artifacts*.

## Features

Everything from the Windows app: multi-engine analysis with MultiPV lines, motif tags, move classification, Win% graph, Coach/Roast/Plain commentary, Match Analysis, My Games (Chess.com sync, world map, batch analysis), Personal Opening Tree, Mistakes Trainer, Me vs Engine (clocks, increments, premoves), Engine vs Engine, ECO openings explorer, endgame drills, sounds, startup-page preference.

What differs on Android, and why:

- **Stockfish is packaged in the APK.** Android 10+ only lets an app execute binaries shipped inside its APK, and the official Stockfish Android builds are statically linked, so a copy downloaded at runtime could not be started. The build downloads `stockfish-android-armv8.tar` from the Stockfish release (`sf_18` by default) and ships it as `lib/arm64-v8a/libstockfish.so`. On first launch it is registered and loaded (the Windows app installs Maia 1500 on first launch instead). The *Stockfish* button on the Engines page re-registers it.
- **Lc0 + Maia** download at runtime like on Windows, but from the official Lc0 Android package (`lc0-<version>-android.apk` in Lc0's latest GitHub release). The app extracts `lib/<abi>/liblc0.so` from it. That binary is dynamically linked, so on Android 10+ it can be started through the system linker. Maia 1500 weights are bundled (as on Windows); 1100/1900 download from the Maia project.
- **Caissa, Obsidian, Berserk:** their GitHub releases contain no Android builds, so these buttons report that. Add an Android ARM64 build with *Tap to add*.
- **Your own engines:** *Tap to add* copies an Android/Linux ARM64 UCI binary (or `.pb.gz` weights) into `engines/custom/`. On Android 10+ such a binary must be dynamically linked (built with the NDK); the app explains when it is not.
- **Touch:** long-press + drag on the board draws an arrow (desktop: right-drag). Long-press on one square toggles a highlight (desktop: right-click).
- **Layout:** below 1200 px width the UI is a single column (board first, then the panel for the current mode). Wider screens such as tablets in landscape keep the three-column desktop layout.
- **Background:** live analysis stops when the app goes to the background and resumes when you come back. If Android kills an engine process in the background, it is restarted automatically on the next analysis request.
- **Privacy:** the local server only answers requests that carry a secret cookie generated at each app start, which only the app's WebView has, so other apps on the phone cannot use it.

## Options (`gradle.properties`, or `-P<name>=<value>`)

| Property | Default | Meaning |
|---|---|---|
| `chessstudio.bundleStockfish` | `true` | Package Stockfish in the APK |
| `chessstudio.stockfishTag` | `sf_18` | Stockfish release tag to package |
| `chessstudio.stockfishArm64` | `armv8` | `armv8-dotprod` is faster but needs an ARMv8.2 CPU |
| `chessstudio.stockfishArmv7` | *(empty)* | e.g. `armv7-neon` to also package a 32-bit build |

## Notes

- The x86_64 ABI exists only so the app runs in the Android emulator. There is no x86_64 Stockfish, so the emulator has the UI but no bundled engine.
- Stockfish and Lc0 are GPLv3. If you distribute an APK that contains Stockfish, you must also offer Stockfish's source code.
- Google Play does not allow apps to download executable code. The runtime engine downloads (Lc0, custom engines) are fine for sideloading. A Play Store build would need every engine packaged in the APK.
- Stockfish 18's Android binaries were built with NDK r27. If a future 16 KB-page device refuses to start the packaged engine, package a newer Stockfish release with `chessstudio.stockfishTag`.

## Testing the same server on a desktop

`src/main_posix.cpp` is a headless build of the same server for Linux/macOS:

```bash
cmake -S . -B build-posix && cmake --build build-posix
./build-posix/chess_studio_headless --root=.            # open the printed URL in a browser
# phone layout in a desktop browser (copies the overlay into web/ for testing only):
cp android/app/src/main/web-overlay/* web/ && ./build-posix/chess_studio_headless --root=. --mobile-overlay
```
