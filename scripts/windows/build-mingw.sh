#!/usr/bin/env bash
# TowelOffice MSYS2 / MinGW-w64 build for Windows.
#
# Use this when you build with the MSYS2 mingw64 toolchain instead of Visual
# Studio. It builds the Rust FFI, the Qt applications, runs the tests, stages a
# runnable portable tree (FFI + Qt + MinGW runtime DLLs), and zips it.
#
# Run from an MSYS2 "MINGW64" shell:
#   ./scripts/windows/build-mingw.sh
#
# Optional environment:
#   TOWELOFFICE_RUST_TOOLCHAIN  rustup toolchain name (e.g. stable-x86_64-pc-windows-gnu)

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"
BUILD_DIR="$REPO_ROOT/build/windows-mingw"
DIST_DIR="$REPO_ROOT/dist"
STAGE_DIR="$DIST_DIR/mingw-stage"
PACKAGE_DIR="$DIST_DIR/packages"
CARGO_TARGET_DIR_POSIX="$REPO_ROOT/build/cargo-target"
CARGO_TARGET_DIR="$(cygpath -m "$CARGO_TARGET_DIR_POSIX")"
REPO_ROOT_WIN="$(cygpath -m "$REPO_ROOT")"
BUILD_DIR_WIN="$(cygpath -m "$BUILD_DIR")"
EXES=(towel-launcher towel-database towel-writer towel-spreadsheet towel-slideshow towel-desktop-publishing towel-vector towel-installer)
VERSION="0.1.0"
CONFIGURATION="Release"
SKIP_TESTS=0
SKIP_PACKAGE=0
RUST_TOOLCHAIN="${TOWELOFFICE_RUST_TOOLCHAIN:-}"

usage() {
  cat <<'USAGE'
Usage: scripts/windows/build-mingw.sh [options]

Options:
  --debug             Build Debug instead of Release
  --skip-tests        Skip Rust/C++ tests
  --skip-package      Stage the portable tree but do not create the zip
  -h, --help          Show this help
USAGE
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --debug) CONFIGURATION="Debug"; shift ;;
    --skip-tests) SKIP_TESTS=1; shift ;;
    --skip-package) SKIP_PACKAGE=1; shift ;;
    -h|--help) usage; exit 0 ;;
    *) echo "Unknown argument: $1" >&2; usage; exit 2 ;;
  esac
done

step() { echo ""; echo "=== $* ==="; }

step "TowelOffice Windows (MinGW) build"
echo "Repo:          $REPO_ROOT"
echo "Configuration: $CONFIGURATION"

# rustup installs its shims in ~/.cargo/bin, which is not always present in a
# fresh MSYS2 login shell.
export PATH="$HOME/.cargo/bin:$PATH"

if [[ -z "$RUST_TOOLCHAIN" ]]; then
  if ! rustc -vV 2>/dev/null | grep -q 'host: .*windows-gnu'; then
    if rustup toolchain list 2>/dev/null | grep -q '^stable-x86_64-pc-windows-gnu'; then
      RUST_TOOLCHAIN="stable-x86_64-pc-windows-gnu"
    fi
  fi
fi
CARGO=(cargo)
if [[ -n "$RUST_TOOLCHAIN" ]]; then
  CARGO=(cargo "+$RUST_TOOLCHAIN")
fi

step "Step 1: Check prerequisites"
missing=0
for cmd in gcc g++ cmake ninja ctest; do
  if ! command -v "$cmd" >/dev/null 2>&1; then
    echo "Missing: $cmd" >&2
    missing=1
  fi
done
if ! command -v windeployqt6 >/dev/null 2>&1 && ! command -v windeployqt >/dev/null 2>&1; then
  echo "Missing: windeployqt6/windeployqt (install mingw-w64-x86_64-qt6-base)" >&2
  missing=1
fi
if ! command -v "${CARGO[0]}" >/dev/null 2>&1; then
  echo "Missing: cargo (install Rust from https://rustup.rs)" >&2
  missing=1
fi
CBINDGEN="$(command -v cbindgen || command -v cbindgen.exe || true)"
if [[ -z "$CBINDGEN" ]]; then
  for candidate in "$HOME/.cargo/bin/cbindgen" "$HOME/.cargo/bin/cbindgen.exe"; do
    if [[ -x "$candidate" ]]; then
      CBINDGEN="$candidate"
      break
    fi
  done
fi
if [[ -z "$CBINDGEN" ]]; then
  echo "Missing: cbindgen (cargo install cbindgen --locked --version 0.27.0)" >&2
  missing=1
fi
if [[ $missing -ne 0 ]]; then
  exit 1
fi

WINDEPLOYQT="$(command -v windeployqt6 || command -v windeployqt)"
QT_PREFIX="$(qmake6 -query QT_INSTALL_PREFIX 2>/dev/null || qmake -query QT_INSTALL_PREFIX 2>/dev/null || true)"
if [[ -z "$QT_PREFIX" ]]; then
  QT_PREFIX="/mingw64"
fi

step "Step 2: Tool versions"
"${CARGO[@]}" --version
rustc --version
g++ --version | head -n1
cmake --version | head -n1
ninja --version
"$CBINDGEN" --version
echo "Qt prefix:   $QT_PREFIX"
echo "windeployqt: $WINDEPLOYQT"

mkdir -p "$BUILD_DIR" "$DIST_DIR" "$STAGE_DIR" "$PACKAGE_DIR"
export CARGO_TARGET_DIR
export CC=gcc
export CXX=g++

step "Step 3: Rust checks and FFI build"
(cd "$REPO_ROOT" && "${CARGO[@]}" fmt --all --check)
(cd "$REPO_ROOT" && "${CARGO[@]}" clippy --workspace --all-targets -- -D warnings)
if [[ "$CONFIGURATION" == "Release" ]]; then
  (cd "$REPO_ROOT" && "${CARGO[@]}" build --workspace --release)
else
  (cd "$REPO_ROOT" && "${CARGO[@]}" build --workspace)
fi
if [[ $SKIP_TESTS -eq 0 ]]; then
  (cd "$REPO_ROOT" && "${CARGO[@]}" test --workspace)
fi

step "Step 4: Verify the committed C header"
GENERATED_HEADER="$BUILD_DIR/toweloffice.generated.h"
GENERATED_HEADER_WIN="$BUILD_DIR_WIN/toweloffice.generated.h"
(cd "$REPO_ROOT" && "$CBINDGEN" --config crates/ffi/cbindgen.toml --crate toweloffice-ffi --output "$GENERATED_HEADER_WIN")
COMMITTED_HEADER_CONTENT="$(cat "$REPO_ROOT/crates/ffi/include/toweloffice.h")"
GENERATED_HEADER_CONTENT="$(cat "$GENERATED_HEADER")"
if [[ "$COMMITTED_HEADER_CONTENT" != "$GENERATED_HEADER_CONTENT" ]]; then
  echo "ERROR: Generated C header differs from the committed header." >&2
  if command -v diff >/dev/null 2>&1; then
    diff -u "$REPO_ROOT/crates/ffi/include/toweloffice.h" "$GENERATED_HEADER" || true
  fi
  exit 2
fi
echo "Generated header matches the committed header."

step "Step 5: Configure and build the Qt applications"
cmake -S "$REPO_ROOT_WIN" -B "$BUILD_DIR_WIN" -G Ninja \
  -DCMAKE_BUILD_TYPE="$CONFIGURATION" \
  -DCMAKE_CXX_COMPILER=g++ \
  -DCMAKE_PREFIX_PATH="$QT_PREFIX" \
  -DTOWELOFFICE_PREBUILT_FFI=ON \
  -DTOWELOFFICE_PREBUILT_FFI_DIR="$CARGO_TARGET_DIR/$([[ "$CONFIGURATION" == "Release" ]] && echo release || echo debug)" \
  -DTOWELOFFICE_BUILD_TESTS=ON \
  -DTOWELOFFICE_BUILD_INSTALLER=ON
cmake --build "$BUILD_DIR_WIN" -j "$(nproc)"

# Make the build tree directly runnable too: deploy the Qt runtime and plugins
# next to the build-tree executables, not just in the portable stage. Analyze
# every executable because they use different Qt modules (PrintSupport etc.).
# Without this, launching build/windows-mingw/*.exe outside an MSYS2 shell fails
# with "no Qt platform plugin" or a missing Qt6*.dll system error.
for exe in "${EXES[@]}"; do
  if [[ -f "$BUILD_DIR/$exe.exe" ]]; then
    "$WINDEPLOYQT" --release --no-translations --compiler-runtime \
      --dir "$BUILD_DIR" "$BUILD_DIR/$exe.exe" >/dev/null
  fi
done

if [[ $SKIP_TESTS -eq 0 ]]; then
  (cd "$BUILD_DIR" && ctest --output-on-failure -C "$CONFIGURATION")
fi

step "Step 6: Stage a runnable portable tree"
rm -rf "$STAGE_DIR"
mkdir -p "$STAGE_DIR"

for exe in "${EXES[@]}"; do
  found="$(find "$BUILD_DIR" -type f -name "$exe.exe" | head -n1 || true)"
  if [[ -z "$found" ]]; then
    echo "ERROR: $exe.exe was not built" >&2
    exit 1
  fi
  cp "$found" "$STAGE_DIR/"
done

FFI_DIR="$CARGO_TARGET_DIR_POSIX/$([[ "$CONFIGURATION" == "Release" ]] && echo release || echo debug)"
if [[ ! -f "$FFI_DIR/toweloffice_ffi.dll" ]]; then
  echo "ERROR: toweloffice_ffi.dll not found in $FFI_DIR" >&2
  exit 1
fi
cp "$FFI_DIR/toweloffice_ffi.dll" "$STAGE_DIR/"

# Qt runtime, platform plugin, and module DLLs. Analyze every executable so
# PrintSupport/Network/Svg dependencies are all covered.
for exe in "${EXES[@]}"; do
  "$WINDEPLOYQT" --release --no-translations --compiler-runtime \
    --dir "$STAGE_DIR" "$STAGE_DIR/$exe.exe" >/dev/null
done

# MinGW runtime DLLs are required even when windeployqt already copied them.
GXX_DIR="$(dirname "$(command -v g++)")"
for dll in libgcc_s_seh-1.dll libstdc++-6.dll libwinpthread-1.dll; do
  if [[ -f "$GXX_DIR/$dll" ]]; then
    cp -f "$GXX_DIR/$dll" "$STAGE_DIR/"
  fi
done

# Resources, licences, format specification, and notices.
mkdir -p "$STAGE_DIR/resources" "$STAGE_DIR/format-spec"
cp -R "$REPO_ROOT/installer/resources/." "$STAGE_DIR/resources/"
cp "$REPO_ROOT/LICENSE" "$STAGE_DIR/LICENSE.txt"
cp "$REPO_ROOT/third_party/NOTICES.md" "$STAGE_DIR/NOTICES.md"
cp -R "$REPO_ROOT/format/spec/." "$STAGE_DIR/format-spec/"
echo "Staged portable tree: $STAGE_DIR"

step "Step 7: Package"
if [[ $SKIP_PACKAGE -eq 0 ]]; then
  ZIP_PATH="$PACKAGE_DIR/TowelOffice-$VERSION-windows-mingw-x64-portable.zip"
  rm -f "$ZIP_PATH"
  WIN_STAGE="$(cygpath -w "$STAGE_DIR")"
  WIN_ZIP="$(cygpath -w "$ZIP_PATH")"

  POWERSHELL="$(command -v powershell.exe || command -v powershell || true)"
  if [[ -z "$POWERSHELL" && -n "${SYSTEMROOT:-}" ]]; then
    candidate="$(cygpath -u "$SYSTEMROOT")/System32/WindowsPowerShell/v1.0/powershell.exe"
    [[ -x "$candidate" ]] && POWERSHELL="$candidate"
  fi

  if [[ -n "$POWERSHELL" ]]; then
    "$POWERSHELL" -NoProfile -Command \
      "Compress-Archive -Path '$WIN_STAGE\\*' -DestinationPath '$WIN_ZIP' -Force"
  elif command -v zip >/dev/null 2>&1; then
    (cd "$STAGE_DIR" && zip -r -q "$ZIP_PATH" .)
  else
    echo "ERROR: neither PowerShell nor zip is available to create the portable archive." >&2
    exit 1
  fi
  echo "Created $ZIP_PATH"
else
  echo "Skipping packaging (--skip-package)."
fi

step "Step 8: SHA256SUMS"
SUM_FILE="$DIST_DIR/SHA256SUMS.txt"
: > "$SUM_FILE"
if compgen -G "$PACKAGE_DIR/*" > /dev/null; then
  (cd "$PACKAGE_DIR" && sha256sum * > "$SUM_FILE")
  cat "$SUM_FILE"
else
  echo "No packages to hash."
fi

step "Build complete"
echo "Portable tree: $STAGE_DIR"
echo "Run: $STAGE_DIR/towel-launcher.exe"
