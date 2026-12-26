#!/usr/bin/env bash
set -euo pipefail

# Portable pinned CPU-0 benchmark comparing upstream shipped Math::norm,
# native fast-path backport (perf/math-norm-fast-hypot), and proved Rattle FFI kernels.
#
# Environment variables:
#   REPO_ROOT             Path to geographiclib checkout (default: git top-level)
#   RATTLE_DSP            Path to rattlecage checkout (default: $HOME/rattle)
#   RATTLE_BAZEL_DISK_CACHE  Bazel disk cache (default: $HOME/.cache/rattle-bazel-disk-cache)
#   CXX                   C++ compiler (default: g++)
#   TOPIC_BRANCH          Clean native optimization branch (default: perf/math-norm-fast-hypot)
#   BASE_REF              Upstream base ref (default: upstream/main)

REPO_ROOT="${REPO_ROOT:-$(git rev-parse --show-toplevel)}"
RATTLE_DSP="${RATTLE_DSP:-$HOME/rattle}"
DISK_CACHE="${RATTLE_BAZEL_DISK_CACHE:-$HOME/.cache/rattle-bazel-disk-cache}"
CXX="${CXX:-g++}"
TOPIC_BRANCH="${TOPIC_BRANCH:-perf/math-norm-fast-hypot}"
BASE_REF="${BASE_REF:-upstream/main}"

WORK="${TMPDIR:-/tmp}/geographiclib-rattle-bench.$$"
trap 'rm -rf "$WORK"' EXIT
mkdir -p "$WORK/base_src" "$WORK/cand_src"

echo "=== 1. Build proved libgeographiclib_rattle.so ==="
(
  cd "$REPO_ROOT/rattle_opt"
  bazel build \
    --disk_cache="$DISK_CACHE" \
    --override_module=rattle="$RATTLE_DSP/rattle" \
    --override_module=rattle_dsp_proofs="$RATTLE_DSP/proofs" \
    //:geographiclib_bridge //:libgeographiclib_rattle.so
)
cp -f "$REPO_ROOT/rattle_opt/bazel-bin/libgeographiclib_rattle.so" "$WORK/"

echo "=== 2. Build upstream baseline ($BASE_REF) and candidate ($TOPIC_BRANCH) with $CXX ==="
git -C "$REPO_ROOT" archive "$BASE_REF" | tar -x -C "$WORK/base_src"
git -C "$REPO_ROOT" archive "$TOPIC_BRANCH" | tar -x -C "$WORK/cand_src"

cmake -S "$WORK/base_src" -B "$WORK/base_build" -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_COMPILER="$CXX" -DBUILD_MANPAGES=OFF >/dev/null
cmake --build "$WORK/base_build" --target GeographicLib_SHARED -j"$(nproc)" >/dev/null

cmake -S "$WORK/cand_src" -B "$WORK/cand_build" -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_COMPILER="$CXX" -DBUILD_MANPAGES=OFF >/dev/null
cmake --build "$WORK/cand_build" --target GeographicLib_SHARED -j"$(nproc)" >/dev/null

"$CXX" -O3 -std=c++17 -fno-trapping-math -fno-math-errno -Wall -Wextra -Werror \
  -I"$WORK/base_src/include" -I"$WORK/base_build/include" -I"$REPO_ROOT/rattle_opt/include" \
  "$REPO_ROOT/rattle_opt/harness/bench_rattle_ffi.cpp" \
  -L"$WORK/base_build/src" -Wl,-rpath,"$WORK/base_build/src" -lGeographicLib \
  -L"$WORK" -Wl,-rpath,"$WORK" -lgeographiclib_rattle -lm \
  -o "$WORK/bench_base"

"$CXX" -O3 -std=c++17 -fno-trapping-math -fno-math-errno -Wall -Wextra -Werror \
  -I"$WORK/cand_src/include" -I"$WORK/cand_build/include" -I"$REPO_ROOT/rattle_opt/include" \
  "$REPO_ROOT/rattle_opt/harness/bench_rattle_ffi.cpp" \
  -L"$WORK/cand_build/src" -Wl,-rpath,"$WORK/cand_build/src" -lGeographicLib \
  -L"$WORK" -Wl,-rpath,"$WORK" -lgeographiclib_rattle -lm \
  -o "$WORK/bench_cand"

echo "=== 3. Pinned CPU-0 Benchmark: Upstream Shipped ($BASE_REF, $CXX) ==="
taskset -c 0 "$WORK/bench_base"

echo "=== 4. Pinned CPU-0 Benchmark: Native Backport ($TOPIC_BRANCH, $CXX) ==="
taskset -c 0 "$WORK/bench_cand"
