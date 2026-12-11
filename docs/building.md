# Building TowelOffice

## Prerequisites

### Windows
- PowerShell 7 (recommended) or Windows PowerShell 5.1
- Visual Studio Build Tools 2022 (C++ workload) / `vswhere`
- Rust stable toolchain (`cargo`, `rustc`, `rustfmt`, `clippy`)
- CMake 3.24+
- Ninja
- Qt 6.5+ (MSVC x64), with Widgets/PrintSupport/Svg/SvgWidgets/LinguistTools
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

## Outputs

- `build/` — intermediate build files
- `dist/` — staged binaries and packaged artifacts
- `dist/SHA256SUMS.txt` — checksums for release artifacts

## Notes

- Build scripts write only inside `build/` and `dist/`.
- Build-time downloads (Cargo crates, CMake FetchContent) must be version-pinned and are logged by the scripts.
- No built app or Launcher makes network calls.
