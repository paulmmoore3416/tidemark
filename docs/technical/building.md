# Building and packaging

## Desktop (any Linux)

You need Qt 6.4 or newer (`base`, `declarative`, `wayland`), OpenSSL 3, and a C++17 compiler.

```sh
# Omarchy / Arch
omarchy-pkg-add base-devel qt6-base qt6-declarative qt6-wayland openssl qrencode
# Debian / Ubuntu
sudo apt install build-essential qt6-base-dev qt6-base-dev-tools qt6-declarative-dev qmake6 libssl-dev \
  qml6-module-qtquick-controls qml6-module-qtquick-layouts qml6-module-qtquick-window \
  qml6-module-qtquick-templates qml6-module-qtqml-workerscript qrencode

bin/build      # qmake6 + make  ->  build/tidemark
bin/test       # tests, offscreen
```

The project uses qmake. `tidemark.pro` globs `src/*.{h,cpp}` and compiles QML, the web companion
and translations into the binary through `src/resources.qrc`.

## Omarchy / Arch package

```sh
bin/install    # makepkg -fsi in pkgbuild/: builds, runs check(), installs
```

The package installs:

- `/usr/bin/tidemark`
- icons in `hicolor` (scalable, symbolic, and 16–512 px)
- `tidemark.desktop` (with a *Quick capture* action) and `tidemark-capture.desktop`
- the systemd user unit `tidemark.service`
- `/usr/share/tidemark/{hyprland.conf,waybar-module.jsonc}`
- the docs

## Debian package

```sh
packaging/build-deb.sh                                   # Debian 13 (trixie)
DEBIAN_IMAGE=docker.io/library/ubuntu:25.04 packaging/build-deb.sh
```

The script builds inside a clean container with podman or docker, so the binary links against
Debian's own Qt and OpenSSL. `dh` drives `bin/build`, `bin/test` and the install step in
`packaging/debian/rules`, and `dpkg-shlibdeps` fills in the library dependencies. The output is
`packaging/out/tidemark_<version>_<arch>.deb`.

## Android

```sh
cd android
./gradlew assembleRelease     # app/build/outputs/apk/release/app-release.apk
```

| | |
|---|---|
| Toolchain | AGP 9.5, Gradle 9.9, JDK 21 (see `mise.toml`), compileSdk 37.2, minSdk 26, targetSdk 36 |
| Web assets | `android/app/src/main/assets/web` is a symlink to `src/web`, so the phone and the desktop ship the same UI |
| Signing | From `android/keystore/keystore.properties` (not committed): `storeFile`, `storePassword`, `keyAlias`, `keyPassword`. Without it, release builds use the debug key. |

## Releases

1. Bump `VERSION` in `tidemark.pro`, `pkgver` in `pkgbuild/PKGBUILD`, `packaging/debian/changelog`,
   and `versionName`/`versionCode` in `android/app/build.gradle.kts`.
2. Run `bin/test`, then build the `.pkg.tar.zst`, the `.deb` and the APK.
3. Tag `v<version>` and create a GitHub release with the three artifacts and a `SHA256SUMS` file.
