#!/usr/bin/env bash
# Build script — uses paths WITHOUT spaces (required for OpenSSL/vcpkg on macOS).
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
export VCPKG_ROOT="${VCPKG_ROOT:-$HOME/vcpkg-sim}"
BUILD_DIR="${BUILD_DIR:-$HOME/network-sim-build}"
BUILD_TYPE="${BUILD_TYPE:-Debug}"

if [ ! -d "$VCPKG_ROOT" ]; then
    echo "Bootstrapping vcpkg at $VCPKG_ROOT..."
    git clone https://github.com/microsoft/vcpkg.git "$VCPKG_ROOT"
    "$VCPKG_ROOT/bootstrap-vcpkg.sh" -disableMetrics
fi

# autotools needed for python3/libb2 via vcpkg on macOS
if ! command -v autoreconf &>/dev/null; then
    echo "Installing autotools via Homebrew..."
    brew install autoconf autoconf-archive automake libtool
fi

echo "==> Configuring ($BUILD_TYPE)..."
cmake -B "$BUILD_DIR" -S "$ROOT" \
    -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" \
    -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
    -DCMAKE_MAKE_PROGRAM=/usr/bin/make \
    -DSIM_BUILD_TESTS=ON \
    -DSIM_BUILD_PYTHON=ON

echo "==> Building..."
cmake --build "$BUILD_DIR" -j"$(sysctl -n hw.ncpu 2>/dev/null || nproc)"

echo "==> Running tests..."
"$BUILD_DIR/cpp/tests/sim_tests"

echo "==> Done."
echo "  sim_server:  $BUILD_DIR/cpp/sim_server"
echo "  sim_engine:  $ROOT/python/bindings/sim_engine*.so"
