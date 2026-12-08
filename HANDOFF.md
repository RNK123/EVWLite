# HANDOFF — EVWLite

## Done
- Modularized all oversized Desktop C++/Qt files (< 780 lines each): split `Theme.h` (`ThemeChromeQss.h`, `ThemeWidgetsQss.h`), `UiUtils.h` (`UiFormatters.h`, `SmoothScroll.h`, `VectorIcons.h`), `PlayerScripts.h` (`PlayerScriptsScrapers.h`, `PlayerScriptsBridge.h`), `LivePortalView.cpp` (`LivePortalBridge.cpp`, `PortalBridgeHelpers.h`), and extracted `TrackerFilter.h`.
- Modularized all oversized Android Kotlin files (< 630 lines each): split `UiComponents.kt` (`UiControls.kt`), `PortalPlayerHud.kt` (`PortalPlayerHudControls.kt`), and `PortalBridgeScript.kt` (`PortalBridgeScrapers.kt`); extracted testable host/tracker filter helpers in `PortalWebViewHolder.kt` with exact-or-subdomain matching.
- Expanded unit tests: Desktop CTest from 1 to 3 targets (`EvwLiteParsersAndCacheTest`, `EvwLiteTrackerFilterTest`, `EvwLitePortalBridgeAndFormattersTest`); Android JUnit from 16 to 25 tests across 4 classes (`EvwParsersTest`, `UiFormattersTest`, `PortalHostFilterAndBridgeTest`, `EvwModelsAndResultsTest`).
- Updated `GEMINI.md` with current module layout, exact Gradle path, and test suites.

## Current state
- Clean Git tree on `main`; all desktop and Android source files are < 800 lines.
- Desktop Release build (`cmake --build desktop/build -j4`) and all 3 CTest targets pass (0.03s).
- Android `testDebugUnitTest` (25/25 JUnit tests) passes.
- Key invariants verified by tests: `live.evwsports.com`, `kiswe.com`, `stripe.com`, `accounts.google.com`, and video CDNs are never blocked by tracker filters, and suffix-spoofing hosts are rejected.

## Next
- Run `assembleDebug` or manual runtime smoke test on device/desktop if UI layout changes are made next.
- Keep desktop 180 Hz rendering flicker-free and preserve session persistence on `live.evwsports.com`.
