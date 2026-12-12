# Building TowelOffice

## Prerequisites

### Windows
- PowerShell 7 (recommended) or Windows PowerShell 5.1
- Visual Studio Build Tools 2022 (C++ workload) / `vswhere`
- Rust stable toolchain (`cargo`, `rustc`, `rustfmt`, `clippy`)
- CMake 3.24+
- Ninja
- Qt 6.5+ (MSVC x64), with Widgets/PrintSupport/Svg/SvgWidgets (LinguistTools is optional and only needed to rebuild `.qm` translations)
- Inno Setup 6 (`ISCC.exe`) for packaging
- `signtool.exe` (Windows SDK) when signing
- `cbindgen` (`cargo install cbindgen`)

### Linux
- GCC or Clang, CMake 3.24+, Ninja
- Rust stable toolchain
- Qt 6.5+ dev packages
- linuxdeploy / appimagetool for AppImage
- flatpak-builder for Flatpak
- cbindgen

## One-command builds

Windows (PowerShell):

```powershell
./scripts/windows/build.ps1 -QtDir C:\Qt\6.7.2\msvc2019_64
```

Windows (Command Prompt):

```cmd
scripts\windows\build.cmd -QtDir C:\Qt\6.7.2\msvc2019_64
```

Linux:

```bash
./scripts/linux/build.sh --qt-dir /opt/Qt/6.7.2/gcc_64
```

## Manual MinGW/MSYS2 build (Windows)

The one-command Windows script targets MSVC. A GCC build is also supported,
which is useful on machines without Visual Studio:

```bash
# In an MSYS2 MinGW64 shell:
pacman -S --needed mingw-w64-x86_64-gcc mingw-w64-x86_64-cmake \
    mingw-w64-x86_64-ninja mingw-w64-x86_64-qt6-base mingw-w64-x86_64-qt6-svg
rustup toolchain install stable-x86_64-pc-windows-gnu

export PATH=/mingw64/bin:$PATH
cargo +stable-x86_64-pc-windows-gnu build --release -p toweloffice-ffi

cmake -S . -B build/windows-mingw -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_CXX_COMPILER=g++ \
    -DCMAKE_PREFIX_PATH=/mingw64 \
    -DTOWELOFFICE_PREBUILT_FFI=ON \
    -DTOWELOFFICE_PREBUILT_FFI_DIR="$PWD/build/cargo-target/release"
cmake --build build/windows-mingw
```

`TOWELOFFICE_PREBUILT_FFI=ON` skips FetchContent/Corrosion and imports the
already-built `toweloffice_ffi` shared library from
`TOWELOFFICE_PREBUILT_FFI_DIR`. The directory must contain the DLL/`.so` and its
import library (`libtoweloffice_ffi.dll.a` for MinGW, `toweloffice_ffi.dll.lib`
for MSVC). Set `CARGO_TARGET_DIR` consistently if you use a custom target
directory. Copy `toweloffice_ffi.dll` next to the executables (and set
`PATH`/`QT_PLUGIN_PATH` for Qt) when running them from the build tree.

## Dictionaries

The English word list is generated offline from the vendored Hunspell pair:

```sh
python scripts/generate_dictionaries.py \
    --aff dictionaries/data/en_US.aff \
    --dic dictionaries/data/en_US.dic \
    --out installer/resources/dictionaries/en_US.txt
python dictionaries/tools/validate_dictionaries.py
```

The generated `en_US.txt` is committed so a clean build never needs the Python
step or network access. To add a locale, place its `.aff`/`.dic` pair and
license in `dictionaries/data/`, then rerun the generator.

## Outputs

- `build/` — intermediate build files
- `dist/` — staged binaries and packaged artifacts
- `dist/SHA256SUMS.txt` — checksums for release artifacts

## Notes

- Build scripts write only inside `build/` and `dist/`.
- Build-time downloads (Cargo crates, CMake FetchContent) must be version-pinned and are logged by the scripts.
- No built app or Launcher makes network calls.
