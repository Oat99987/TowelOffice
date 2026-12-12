# TowelOffice

TowelOffice is a free, open source, offline desktop office suite for Windows and Linux.

This repository contains the full suite: a shared Rust core, a C ABI boundary, Qt desktop apps, the Launcher, the Installer, build scripts, packaging, the file-format specification, and tests.

## Status

See [docs/status.md](docs/status.md) for an honest implemented-vs-remaining breakdown.


This is a working v0.1.0 foundation. The Rust core, C ABI, Qt apps, offline
dictionary, build scripts, packaging, and tests are implemented; the remaining
fidelity gaps are listed in the status document.

## Platforms

- Windows 10 and later, x86-64 (MSVC)
- Linux, x86-64, glibc-based distributions (GCC or Clang)

macOS is out of scope for v1.

## Architecture

- `crates/core` (`toweloffice-core`): memory-safe Rust core. All parsing and document logic lives here. `#![forbid(unsafe_code)]`.
- `crates/ffi` (`toweloffice-ffi`): thin C ABI boundary with opaque handles. The only crate allowed to contain `unsafe`.
- `crates/spec`: schema/corpus tooling.
- `apps/*`: Qt Widgets C++ applications. UI only; no parsing logic and no raw file bytes.
- `installer/`: Qt Installer application (the only component that may use the network, and only when the user starts it).

## Network rules

- The apps and the Launcher make no network calls, ever.
- The Installer is the only component that uses the network, and only to download release assets from the project's GitHub Releases when the user starts it.
- No telemetry, no crash reporting, no update checks in v1.

## Build

See [`docs/building.md`](docs/building.md).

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

Windows without Visual Studio (MSYS2 MinGW64 shell):

```bash
./scripts/windows/build-mingw.sh
```

## License

GPLv3. See [LICENSE](LICENSE).

Qt is used under LGPLv3, dynamically linked. Third-party notices are in [`third_party/NOTICES.md`](third_party/NOTICES.md).

