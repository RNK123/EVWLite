# HANDOFF — EVWLite

## Done
- Initialized Git repository with clean `.gitignore` (excludes `desktop/build/`, `android/build/`, `.gradle/`, `.kotlin/`, APKs, keystores, and Arch package outputs).
- Added concise project guide in `GEMINI.md` with C++/Qt desktop & Android Gradle build/test commands and key invariants.

## Current state
- Clean Git baseline on `main` (desktop C++/Qt client under `desktop/`, Android Kotlin/Compose app under `android/`).
- Known context from prior session: desktop targets smooth 180 Hz rendering; watch for main-page flicker regressions and keep `live.evwsports.com` auth/payment/video untouched by tracker blocking.
- Large files (>850 lines) to split incrementally when next touched: `UiComponents.kt`, `Theme.h`, `UiUtils.h`, `PlayerScripts.h`, `PortalPlayerHud.kt`, `LivePortalView.cpp`.

## Next
- Build & run tests before making new changes (`ctest` + `testDebugUnitTest`); keep expanding test coverage as modules are modified.
