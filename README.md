<p align="center">
  <img src="assets/logo.svg" alt="EVWLite logo" width="112" height="112">
</p>

<h1 align="center">EVWLite</h1>

Application hybride **ultra-rapide et légère** pour **EVW Sports** (East vs. West & King of the Table), conçue pour **CachyOS (Desktop)** et **Android**.

## Architecture

- **Navigation native instantanée** (cache disque + HTTP/2, zéro surcharge navigateur au démarrage) :
  - **Événements & Cartes de matchs** (`evwsports.com/wp-json/wp/v2/pages`) avec affiches haute résolution et horaires globaux.
  - **Classements** (`evwsports.com/rankings/`) filtrables par bras (Droit / Gauche), division et recherche d'athlète.
  - **Résultats EVW & KOTT** (`evw-results`, `kott-results`) avec **Mode Anti-Spoiler** (masque les vainqueurs et scores, clic pour révéler).
- **Portail Live / PPV authentifié** (`https://live.evwsports.com/`) :
  - Connexion à votre vrai compte EVW Sports avec **persistance de session** (cookies + localStorage).
  - **Blocage des trackers non-essentiels** (Tidio, Analytics, Meta Pixel, etc.) sans jamais bloquer l'auth, les paiements ou les flux vidéo.
  - **Raccourcis clavier** : `Espace`/`K` (lecture/pause), `F`/`F11` (plein écran), `M` (muet), `←`/`→` (±5s), `J`/`L` (±10s), `↑`/`↓` (volume), `<`/`>` (vitesse), `0`–`9` (saut en %), `Ctrl+1`–`4` (onglets), `Ctrl+F` (recherche).

---

## CachyOS (Desktop — C++20 / Qt6)

### Prérequis (CachyOS / Arch)
```bash
sudo pacman -S cmake ninja qt6-base qt6-webengine
```

### Compilation & Installation
```bash
cmake -S desktop -B desktop/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build desktop/build
ctest --test-dir desktop/build --output-on-failure
./desktop/install.sh
```
Le binaire est compilé avec `-O3 -march=native -mtune=native -flto=auto` et installé dans `~/.local/bin/evwlite` avec son lanceur `.desktop`.

### Widevine DRM (CachyOS)
`EVWLite` détecte automatiquement `libwidevinecdm.so` s'il est présent sur le système (Chromium, Google Chrome, Brave ou via `EVWLITE_WIDEVINE_PATH=/chemin/vers/libwidevinecdm.so`).

---

## Android (Kotlin / Jetpack Compose)

### Compilation & Installation
```bash
cd android
./gradlew testDebugUnitTest assembleRelease
adb install -r app/build/outputs/apk/release/EVWLite-release.apk
```

---

## Releases automatiques (GitHub Actions)

Le workflow `.github/workflows/release.yml` génère et publie automatiquement sur **GitHub Releases** :
- **CachyOS / Arch Linux (`x86_64_v3`)** : `EVWLite-<version>-cachyos-x86_64_v3.pkg.tar.zst` + `PKGBUILD`
- **Linux portable (AppImage)** : `EVWLite-<version>-x86_64.AppImage` (Qt 6.8 + QtWebEngine embarqués)
- **Android (APK)** : `EVWLite-<version>-android.apk` (compilé avec R8)
- **Empreintes** : `SHA256SUMS.txt`

### Déclencher une release
- **Automatique par tag** :
  ```bash
  git tag v1.0.0
  git push origin v1.0.0
  ```
- **Manuelle** : onglet **Actions → Release EVWLite → Run workflow** en indiquant la version souhaitée.

### Build local des paquets
```bash
./scripts/build-cachyos-pkg.sh 1.0.0   # Génère dist/EVWLite-1.0.0-cachyos-x86_64_v3.pkg.tar.zst
./scripts/build-appimage.sh 1.0.0      # Génère dist/EVWLite-1.0.0-x86_64.AppImage
```

*(Optionnel Android — signature de production : configurez les secrets GitHub `ANDROID_KEYSTORE_BASE64`, `ANDROID_KEYSTORE_PASSWORD`, `ANDROID_KEY_ALIAS` et `ANDROID_KEY_PASSWORD` ; sinon l'APK release utilise automatiquement la signature debug.)*
