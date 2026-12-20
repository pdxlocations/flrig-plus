# Building flrig+

The application is **flrig+**; the executable and repository are **flrig-plus**.
Build each target on its matching host. The targets generate Autotools files,
configure outside the source tree, compile and package into `dist/`.

| Target | Host | Output |
| --- | --- | --- |
| `make -f build.mk macos` | macOS | DMG containing `flrig+.app` |
| `make -f build.mk linux` | Linux | architecture-specific tar.gz |
| `make -f build.mk windows` | Windows, MSYS2 UCRT64 | x86_64 ZIP with runtime DLLs |

The GitHub Actions build workflow runs these three targets and uploads the
packages as workflow artifacts. Builds have no Developer ID signature or notarization;
macOS bundles are ad-hoc signed after bundling their libraries. Hamlib's `rigctld` is an
optional, separately installed runtime dependency for the rigctl server.

## macOS

Install Xcode Command Line Tools and the Homebrew dependencies:

```sh
brew install autoconf automake fltk pkg-config
make -f build.mk macos
```

The DMG bundles the application's non-system dynamic libraries. Open the
`flrig+.app` inside it. This is a native architecture build, not a universal
binary. The workflow uses the architecture supplied by its macOS runner.

## Linux

On Debian/Ubuntu:

```sh
sudo apt-get install autoconf automake g++ libfltk1.3-dev libjpeg-dev libpng-dev libxft-dev libxinerama-dev libudev-dev
make -f build.mk linux
```

The tarball contains `bin/flrig-plus`, a desktop entry, icon and license. It
requires the matching system runtime libraries; it is not a statically linked
AppImage. To install into a prefix, use `make install` from `build/linux`.

## Windows

Use an **MSYS2 UCRT64** terminal:

```sh
pacman -S --needed base-devel git autoconf automake mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-fltk mingw-w64-ucrt-x86_64-python mingw-w64-ucrt-x86_64-pkgconf
make -f build.mk windows
```

Extract the ZIP and keep its DLLs beside `flrig-plus.exe`. The package helper
collects recursive MinGW runtime dependencies and fails if one is missing.
The existing NSIS installer target is also retained when `makensis` is available.

## Options and direct Autotools builds

Set `FLTK_CONFIG` to select FLTK 1.3 or 1.4. `BUILD_DIR`, `BUILD_JOBS`, `CXXFLAGS`
and `LDFLAGS` can customize the convenience targets. For example:

```sh
BUILD_JOBS=8 FLTK_CONFIG=/path/to/fltk-config make -f build.mk macos
```

For additional configure options, call the script directly:

```sh
bash scripts/build-target.sh linux --prefix=/opt/flrig-plus
```

Or use the stock Autotools workflow:

```sh
autoreconf -fi
mkdir -p build/native
cd build/native
../../configure CXXFLAGS='-std=gnu++11'
make -j4
./src/flrig-plus
```

The stock configuration directory and `flrig.prefs` are retained so existing
radio settings and workspace layouts remain available. Use `--config-dir` to
run an isolated profile; avoid opening a radio's serial port from two apps.

## Checks

Calibration/slider tests can run without a desktop or radio:

```sh
for test in log_sort slider_snap ft891_power ft891_swr swr_calibration; do
  c++ -std=c++11 -Isrc/include "tests/${test}_test.cxx" -o "/tmp/${test}-test"
  "/tmp/${test}-test"
done
```

`workspace-smoke` and `rigctl-smoke` are optional native integration targets.
Run GUI tests only in `--test` mode with an isolated configuration directory.
See the test sources and [rigctl server notes](doxygen/user_src_doc/rigctl_server.txt).

The complete launch–tune–quit–relaunch regression uses a simulated FT-891
on a POSIX pseudo-terminal and isolated settings/ports (desktop required):

```sh
python3 tests/ft891_restart_test.py /path/to/build/src/flrig-plus --with-rigctl
```

Omit `--with-rigctl` when Hamlib is not installed. No physical radio is opened.

Run `python3 tests/responsiveness_test.py /path/to/build/src/flrig-plus` to check
command dispatch and shutdown with a three-second poll interval over both a
virtual serial port and fragmented TCP replies. Linux CI runs both regressions
under Xvfb.
