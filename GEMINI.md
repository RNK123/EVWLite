# EVWLite — Project Guide

Hybrid native app for EVW Sports (East vs. West & King of the Table) targeting CachyOS Desktop (C++/Qt) and Android (Kotlin/Jetpack Compose).

## Commands (wrap heavy runs with `bg-build`, max 4 jobs)
- Desktop configure: `bg-build cmake -S desktop -B desktop/build -DCMAKE_BUILD_TYPE=Release`
- Desktop build: `bg-build cmake --build desktop/build -j4`
- Desktop tests: `ctest --test-dir desktop/build --output-on-failure` (3 CTest suites: parsers/cache, tracker filter & scripts, portal bridge & formatters)
- Desktop ASan/UBSan tests: `bg-build cmake -S desktop -B desktop/build-asan -DCMAKE_BUILD_TYPE=Debug -DEVWLITE_SANITIZERS=ON && bg-build cmake --build desktop/build-asan --target evwlite_tests evwlite_tracker_tests evwlite_portal_bridge_tests evwlite_diagnostics_tests -j4 && bg-build ctest --test-dir desktop/build-asan --output-on-failure`
- Diagnostics: `evwlite --logs` / `./scripts/read-logs.sh` (Desktop Qt + WebEngine JS errors + Android uncaught crashes)
- Android tests: `JAVA_HOME=/home/eren/.gemini/antigravity/scratch/.toolchain/jdk-21 bg-build ./android/gradlew -p android testDebugUnitTest` (26 JUnit tests across 5 classes)
- Android APK: `JAVA_HOME=/home/eren/.gemini/antigravity/scratch/.toolchain/jdk-21 bg-build ./android/gradlew -p android assembleDebug`

## Architecture
- `desktop/`: C++20 / Qt6 app:
  - `src/ui/`: `Theme.h` (+ `ThemeChromeQss.h`, `ThemeWidgetsQss.h`), `UiUtils.h` (+ `UiFormatters.h`, `SmoothScroll.h`, `VectorIcons.h`), `LivePortalView.cpp` (+ `LivePortalBridge.cpp`, `PortalBridgeHelpers.h`), `PortalCatalogWidget.cpp`, `ResultsView.cpp`, `EventsView.cpp`, `RankingsView.cpp`, `AccountView.cpp`, `MainWindow.cpp`.
  - `src/web/`: `EvwWebProfile.cpp`, `TrackerFilter.h`, `PlayerScripts.h` (+ `PlayerScriptsScrapers.h`, `PlayerScriptsBridge.h`).
  - `tests/`: `test_parsers.cpp`, `test_tracker_filter.cpp`, `test_portal_bridge.cpp`.
- `android/`: Kotlin / Jetpack Compose app:
  - `app/src/main/java/com/evwlite/app/ui/`: `UiComponents.kt` + `UiControls.kt`, `PortalPlayerHud.kt` + `PortalPlayerHudControls.kt`, `PortalBridgeScript.kt` + `PortalBridgeScrapers.kt`, `PortalWebViewHolder.kt` (host/tracker filter), `PortalCatalogOverlay.kt`, `PortalEventOverlay.kt`, `ResultsScreen.kt`, `EventsScreen.kt`, `RankingsScreen.kt`, `AccountScreen.kt`, `UiFormatters.kt`.
  - `app/src/test/java/com/evwlite/app/`: `EvwParsersTest.kt`, `UiFormattersTest.kt`, `PortalHostFilterAndBridgeTest.kt`, `EvwModelsAndResultsTest.kt`.

## Working Rules
- Never scan `desktop/build/` or `android/build/` / `android/.gradle/`.
- Preserve authenticated `live.evwsports.com` session persistence (cookies/localStorage) and never block auth, payment, or video streams (`evwsports.com`, `kiswe.com`, `stripe.com`, `accounts.google.com`) when filtering trackers.
- Keep smooth 180 Hz desktop rendering without main-page flicker and keep source files modular (< ~800 lines).
