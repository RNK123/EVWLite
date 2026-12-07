# EVWLite — Project Guide

Hybrid native app for EVW Sports (East vs. West & King of the Table) targeting CachyOS Desktop (C++/Qt) and Android (Kotlin/Jetpack Compose).

## Commands (wrap heavy runs with `bg-build`, max 4 jobs)
- Desktop build: `bg-build cmake --build desktop/build -j4` (configure with `cmake -S desktop -B desktop/build -DCMAKE_BUILD_TYPE=Release`)
- Desktop tests: `ctest --test-dir desktop/build --output-on-failure`
- Android build/test: `JAVA_HOME=/home/eren/.gemini/antigravity/scratch/.toolchain/jdk-21 bg-build ./gradlew -p android testDebugUnitTest` (or `assembleDebug`)

## Architecture
- `desktop/`: C++ / Qt app (`src/ui/LivePortalView.cpp`, `ResultsView.cpp`, `PortalCatalogWidget.cpp`, `UiUtils.h`, `src/web/PlayerScripts.h`, `tests/`).
- `android/`: Android Kotlin/Compose app (`app/src/main/java/com/evwlite/app/ui/` — `PortalPlayerHud.kt`, `UiComponents.kt`, `PortalCatalogOverlay.kt`, `PortalBridgeScript.kt`, `ResultsScreen.kt`).

## Working Rules
- Never scan `desktop/build/` or `android/build/` / `android/.gradle/`.
- Preserve authenticated `live.evwsports.com` session persistence (cookies/localStorage) and never block auth, payment, or video streams when filtering trackers.
- Keep smooth 180 Hz desktop rendering without main-page flicker and avoid growing UI files past ~800 lines.
