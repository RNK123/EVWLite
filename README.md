<p align="center">
  <img src="assets/logo.svg" alt="EVWLite logo" width="112" height="112">
</p>

<h1 align="center">EVWLite</h1>

Client hybride léger pour **EVW Sports** (East vs. West & King of the Table), conçu pour **CachyOS / Linux** (C++20 / Qt6) et **Android** (Kotlin / Jetpack Compose).

## Fonctionnalités

- **Navigation native rapide** (cache disque) : événements, cartes de matchs, classements filtrables par bras/division et résultats avec **Mode Anti-Spoiler**.
- **Portail Live / PPV authentifié** (`live.evwsports.com`) : session persistante, blocage des trackers non-essentiels et raccourcis lecteur (`Espace`/`K`, `F`, `M`, `←`/`→`, `J`/`L`, `Ctrl+1`–`4`).
- **Mises à jour intégrées** vérifiées par SHA-256 (CachyOS, AppImage et Android).
- **Widevine DRM** détecté automatiquement sur Linux (`EVWLITE_WIDEVINE_PATH` pour un chemin personnalisé).

## Installation

### CachyOS / Arch Linux

```bash
curl -fsSL https://raw.githubusercontent.com/RNK123/EVWLite/main/scripts/install-cachyos.sh | bash
```

Télécharge le dernier paquet `x86_64_v3` depuis [GitHub Releases](https://github.com/RNK123/EVWLite/releases/latest), vérifie son empreinte SHA-256 et l'installe via `pacman`. Des archives **AppImage** et **APK Android** sont également disponibles dans les Releases.

## Compilation

### Desktop (C++20 / Qt6)

```bash
sudo pacman -S cmake ninja qt6-base qt6-webengine
cmake -S desktop -B desktop/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build desktop/build
ctest --test-dir desktop/build --output-on-failure
./desktop/install.sh
```

### Android (Kotlin / Jetpack Compose)

```bash
cd android
./gradlew testDebugUnitTest assembleRelease
adb install -r app/build/outputs/apk/release/EVWLite-release.apk
```
