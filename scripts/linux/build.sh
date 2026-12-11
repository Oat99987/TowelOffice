#!/usr/bin/env bash
# TowelOffice Linux build script.
# Builds, tests, and packages (AppImage + Flatpak manifest reference) from a clean checkout.
# Writes only to build/ and dist/ inside the repo.

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"
CONFIGURATION="Release"
QT_DIR="${QT_DIR:-}"
CLEAN=0
SKIP_TESTS=0
SKIP_PACKAGE=0
PRESET="linux-gcc"

usage() {
  cat <<'USAGE'
Usage: scripts/linux/build.sh [options]

Options:
  --configuration Release|Debug   Build configuration (default: Release)
  --qt-dir PATH                   Qt 6 install prefix (or set QT_DIR)
  --preset linux-gcc|linux-clang  CMake preset (default: linux-gcc)
  --clean                         Remove build/ and dist/ before starting
  --skip-tests                    Skip test steps
  --skip-package                  Stop after binaries are built/staged
  -h, --help                      Show this help
USAGE
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --configuration) CONFIGURATION="$2"; shift 2 ;;
    --qt-dir) QT_DIR="$2"; shift 2 ;;
    --preset) PRESET="$2"; shift 2 ;;
    --clean) CLEAN=1; shift ;;
    --skip-tests) SKIP_TESTS=1; shift ;;
    --skip-package) SKIP_PACKAGE=1; shift ;;
    -h|--help) usage; exit 0 ;;
    *) echo "Unknown argument: $1" >&2; usage; exit 2 ;;
  esac
done

if [[ "$CONFIGURATION" != "Release" && "$CONFIGURATION" != "Debug" ]]; then
  echo "Invalid --configuration: $CONFIGURATION" >&2
  exit 2
fi

BUILD_DIR="$REPO_ROOT/build/$PRESET"
DIST_DIR="$REPO_ROOT/dist"
STAGE_DIR="$DIST_DIR/stage"
PACKAGE_DIR="$DIST_DIR/packages"
CARGO_TARGET_DIR="$REPO_ROOT/build/cargo-target"

step() {
  echo ""
  echo "=== $* ==="
}

need_cmd() {
  local name="$1" hint="$2"
  if ! command -v "$name" >/dev/null 2>&1; then
    MISSING+=("$name|$hint")
    return 1
  fi
  return 0
}

MISSING=()

step "TowelOffice Linux build"
echo "Repo: $REPO_ROOT"
echo "Configuration: $CONFIGURATION"
echo "Preset: $PRESET"
echo "QtDir: ${QT_DIR:-<unset>}"
echo "Clean: $CLEAN  SkipTests: $SKIP_TESTS  SkipPackage: $SKIP_PACKAGE"

step "Step 1: Check prerequisites"
need_cmd cargo "Install Rust from https://rustup.rs" || true
need_cmd rustc "Install Rust from https://rustup.rs" || true
need_cmd cmake "Install CMake (https://cmake.org/download/)" || true
need_cmd ninja "Install Ninja (ninja-build)" || true
need_cmd cbindgen "Install with: cargo install cbindgen" || true
need_cmd git "Install git" || true

if [[ "$PRESET" == "linux-clang" ]]; then
  need_cmd clang "Install clang" || true
  need_cmd clang++ "Install clang++" || true
else
  need_cmd gcc "Install gcc" || true
  need_cmd g++ "Install g++" || true
fi

if [[ -z "$QT_DIR" ]]; then
  MISSING+=("QT_DIR|Pass --qt-dir /path/to/Qt/6.x/gcc_64 or set QT_DIR")
elif [[ ! -d "$QT_DIR" ]]; then
  MISSING+=("QT_DIR|Qt directory not found: $QT_DIR")
fi

if [[ $SKIP_PACKAGE -eq 0 ]]; then
  # AppImage tools are optional-but-reported; we require linuxdeploy when packaging.
  need_cmd linuxdeploy "Install linuxdeploy (https://github.com/linuxdeploy/linuxdeploy/releases) or use --skip-package" || true
fi

if [[ ${#MISSING[@]} -gt 0 ]]; then
  echo "" >&2
  echo "Missing prerequisites:" >&2
  for m in "${MISSING[@]}"; do
    IFS='|' read -r name hint <<<"$m"
    echo " - $name: $hint" >&2
  done
  exit 1
fi

step "Step 2: Tool versions"
echo "cargo:    $(cargo --version)"
echo "rustc:    $(rustc --version)"
echo "rustfmt:  $(cargo fmt --version)"
echo "clippy:   $(cargo clippy --version)"
echo "cmake:    $(cmake --version | head -n1)"
echo "ninja:    $(ninja --version)"
echo "cbindgen: $(cbindgen --version)"
echo "git:      $(git --version)"

if [[ $CLEAN -eq 1 ]]; then
  step "Clean"
  rm -rf "$BUILD_DIR" "$DIST_DIR" "$CARGO_TARGET_DIR"
fi

mkdir -p "$BUILD_DIR" "$DIST_DIR" "$STAGE_DIR" "$PACKAGE_DIR"
export CARGO_TARGET_DIR
export QT_DIR
export CMAKE_PREFIX_PATH="$QT_DIR${CMAKE_PREFIX_PATH:+:$CMAKE_PREFIX_PATH}"

step "Step 3: Rust checks (fmt, clippy, build, test)"
(cd "$REPO_ROOT" && cargo fmt --all --check)
(cd "$REPO_ROOT" && cargo clippy --workspace --all-targets -- -D warnings)
if [[ "$CONFIGURATION" == "Release" ]]; then
  (cd "$REPO_ROOT" && cargo build --workspace --release)
else
  (cd "$REPO_ROOT" && cargo build --workspace)
fi
if [[ $SKIP_TESTS -eq 0 ]]; then
  (cd "$REPO_ROOT" && cargo test --workspace)
else
  echo "Skipping Rust tests (--skip-tests)."
fi

step "Step 4: Regenerate C header with cbindgen and verify it is committed"
GENERATED_HEADER="$BUILD_DIR/toweloffice.generated.h"
mkdir -p "$(dirname "$GENERATED_HEADER")"
(cd "$REPO_ROOT" && cbindgen --config crates/ffi/cbindgen.toml --crate toweloffice-ffi --output "$GENERATED_HEADER")
if ! diff -u "$REPO_ROOT/crates/ffi/include/toweloffice.h" "$GENERATED_HEADER"; then
  echo "ERROR: Generated C header differs from committed crates/ffi/include/toweloffice.h" >&2
  echo "Run: cbindgen --config crates/ffi/cbindgen.toml --crate toweloffice-ffi --output crates/ffi/include/toweloffice.h" >&2
  exit 2
fi
echo "C header matches committed version."

step "Step 5: Configure and build C++ (CMake preset $PRESET)"
cmake --preset "$PRESET" -DCMAKE_PREFIX_PATH="$QT_DIR" -DCMAKE_BUILD_TYPE="$CONFIGURATION" -S "$REPO_ROOT"
cmake --build --preset "$PRESET" --config "$CONFIGURATION"
if [[ $SKIP_TESTS -eq 0 ]]; then
  ctest --preset "$PRESET" -C "$CONFIGURATION"
else
  echo "Skipping C++ tests (--skip-tests)."
fi

step "Step 6: Stage output"
rm -rf "$STAGE_DIR"
mkdir -p "$STAGE_DIR"

EXES=(towel-launcher towel-database towel-writer towel-spreadsheet towel-slideshow towel-desktop-publishing towel-vector towel-installer)
for exe in "${EXES[@]}"; do
  found=$(find "$BUILD_DIR" -type f -name "$exe" -perm -u+x | head -n1 || true)
  if [[ -n "$found" ]]; then
    cp "$found" "$STAGE_DIR/"
    echo "Staged $exe"
  else
    echo "WARN: $exe not found in build output" >&2
  fi
done

# Rust FFI shared lib
ffi=$(find "$CARGO_TARGET_DIR" -type f -name 'libtoweloffice_ffi.so' | head -n1 || true)
if [[ -z "$ffi" ]]; then
  echo "ERROR: libtoweloffice_ffi.so not found under $CARGO_TARGET_DIR" >&2
  exit 1
fi
cp "$ffi" "$STAGE_DIR/"
echo "Staged $(basename "$ffi")"

mkdir -p "$STAGE_DIR/resources"
cp -R "$REPO_ROOT/installer/resources/." "$STAGE_DIR/resources/"
cp "$REPO_ROOT/LICENSE" "$STAGE_DIR/LICENSE.txt"
cp "$REPO_ROOT/third_party/NOTICES.md" "$STAGE_DIR/NOTICES.md"
mkdir -p "$STAGE_DIR/format-spec"
cp -R "$REPO_ROOT/format/spec/." "$STAGE_DIR/format-spec/"

step "Step 7: Package"
if [[ $SKIP_PACKAGE -eq 0 ]]; then
  VERSION="0.1.0"
  PORTABLE="$PACKAGE_DIR/TowelOffice-$VERSION-linux-x64-portable.tar.gz"
  tar -C "$STAGE_DIR" -czf "$PORTABLE" .
  echo "Created $PORTABLE"

  # AppImage packaging (requires linuxdeploy; Qt plugin is used when available).
  APPDIR="$BUILD_DIR/AppDir"
  rm -rf "$APPDIR"
  mkdir -p "$APPDIR/usr/bin" "$APPDIR/usr/share/toweloffice" "$APPDIR/usr/share/applications" "$APPDIR/usr/share/icons/hicolor/256x256/apps"
  cp "$STAGE_DIR"/towel-* "$APPDIR/usr/bin/" || true
  cp "$STAGE_DIR"/libtoweloffice_ffi.so "$APPDIR/usr/bin/" || true
  cp -R "$STAGE_DIR/resources" "$STAGE_DIR/format-spec" "$STAGE_DIR/LICENSE.txt" "$STAGE_DIR/NOTICES.md" "$APPDIR/usr/share/toweloffice/"
  cp "$REPO_ROOT/packaging/linux/toweloffice-launcher.desktop" "$APPDIR/usr/share/applications/"
  # Placeholder icon: create empty file if no real icon is present.
  if [[ ! -f "$APPDIR/usr/share/icons/hicolor/256x256/apps/toweloffice.png" ]]; then
    : > "$APPDIR/usr/share/icons/hicolor/256x256/apps/toweloffice.png"
  fi

  if command -v linuxdeploy >/dev/null 2>&1; then
    export LINUXDEPLOY_OUTPUT_VERSION="$VERSION"
    # linuxdeploy-plugin-qt is optional; if present it will be picked up via env.
    linuxdeploy --appdir "$APPDIR" -e "$APPDIR/usr/bin/towel-launcher" -d "$APPDIR/usr/share/applications/toweloffice-launcher.desktop" --output appimage || \
      echo "WARN: linuxdeploy failed; portable tarball was created." >&2
    # Move AppImage to dist/packages if produced in cwd
    find "$REPO_ROOT" -maxdepth 2 -type f -name 'TowelOffice*.AppImage' -exec mv -f {} "$PACKAGE_DIR/" \; || true
  else
    echo "WARN: linuxdeploy not found; skipping AppImage (portable tarball created)." >&2
  fi

  echo "Flatpak manifest is at packaging/linux/org.toweloffice.TowelOffice.yml (build with flatpak-builder in a network-enabled build environment)."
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
exit 0
