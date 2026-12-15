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

### Installation en une commande (recommandée)
Depuis un clone du dépôt (ou si le dépôt est privé, avec `gh auth login`) :
```bash
./scripts/install-cachyos.sh
```
Ou directement sans cloner (dépôt public) :
```bash
curl -fsSL https://raw.githubusercontent.com/RNK123/EVWLite/main/scripts/install-cachyos.sh | bash
```
Télécharge automatiquement le dernier paquet précompilé `x86_64_v3` (`.pkg.tar.zst`) depuis GitHub Releases, vérifie son empreinte **SHA-256** et l'installe via `pacman`. Les mises à jour suivantes se font directement dans l'application.

### Compilation depuis les sources (optionnel)
```bash
sudo pacman -S cmake ninja qt6-base qt6-webengine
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

## Releases automatiques & mises à jour dans l'application

Le workflow `.github/workflows/release.yml` génère et publie automatiquement sur **GitHub Releases** :
- **CachyOS / Arch Linux (`x86_64_v3`)** : `EVWLite-<version>-cachyos-x86_64_v3.pkg.tar.zst` + `PKGBUILD`
- **Linux portable (AppImage)** : `EVWLite-<version>-x86_64.AppImage` (Qt 6.8 + QtWebEngine embarqués)
- **Android (APK)** : `EVWLite-<version>-android.apk` (compilé avec R8)
- **Empreintes** : `SHA256SUMS.txt`

### Déclenchement des releases
- **Automatique sur `main`** : chaque push sur `main` modifiant `desktop/`, `android/`, `scripts/` ou `.github/workflows/release.yml` incrémente automatiquement la version SemVer (`BREAKING CHANGE`/`!:` → majeur, `feat:` → mineur, sinon patch) et publie la release (ajoutez `[skip release]` dans le message de commit pour l'ignorer).
- **Par tag explicite** : `git tag v1.2.0 && git push origin v1.2.0`.
- **Manuelle** : onglet **Actions → Release EVWLite → Run workflow** (laisser la version vide pour l'incrément automatique).

### Mises à jour automatiques dans l'application
Desktop (CachyOS & AppImage) et Android vérifient automatiquement la dernière release GitHub au démarrage (désactivable dans **Compte → Préférences** et déclenchable manuellement dans **Compte → Mises à jour**) :
- Vérification d'intégrité **SHA-256** systématique via `SHA256SUMS.txt` avant installation.
- **AppImage** : remplacement atomique du fichier AppImage et redémarrage automatique.
- **CachyOS / Arch** : installation via `pkexec pacman -U --noconfirm` et redémarrage automatique.
- **Android** : téléchargement avec barre de progression, vérification SHA-256 et lancement natif de l'installeur APK via `FileProvider`.

### Build local des paquets
```bash
./scripts/build-cachyos-pkg.sh 1.0.0   # Génère dist/EVWLite-1.0.0-cachyos-x86_64_v3.pkg.tar.zst
./scripts/build-appimage.sh 1.0.0      # Génère dist/EVWLite-1.0.0-x86_64.AppImage
```

### Signature Android persistante (recommandé pour les MAJ in-app Android)
Pour que les mises à jour APK s'installent par-dessus la version précédente sans conflit de signature, configurez une fois un keystore persistant dans les secrets GitHub :
```bash
./scripts/setup-android-signing.sh
```
*(Sans secrets `ANDROID_KEYSTORE_*`, l'APK release utilise une signature debug éphémère.)*
