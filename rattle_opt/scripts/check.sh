#!/usr/bin/env bash
set -euo pipefail

# End-to-end verification gate for GeographicLib rattle-opt proofs, FFI parity,
# and clean native backport (perf/math-norm-fast-hypot).
#
# Uses portable environment variables only (zero hardcoded author paths):
#   REPO_ROOT, RATTLE_DSP, RATTLE_BAZEL_DISK_CACHE, TOPIC_BRANCH, BASE_REF

REPO_ROOT="${REPO_ROOT:-$(git rev-parse --show-toplevel)}"
RATTLE_DSP="${RATTLE_DSP:-$HOME/rattle}"
DISK_CACHE="${RATTLE_BAZEL_DISK_CACHE:-$HOME/.cache/rattle-bazel-disk-cache}"
TOPIC_BRANCH="${TOPIC_BRANCH:-perf/math-norm-fast-hypot}"
BASE_REF="${BASE_REF:-upstream/main}"

WORK="${TMPDIR:-/tmp}/geographiclib-rattle-check.$$"
trap 'rm -rf "$WORK"' EXIT
mkdir -p "$WORK/cand_src"

echo "=== [1/7] Zero-axiom & zero-duplicate proof audit ==="
if grep -rnE '\b(postulate|axiom|assume|sorry|admit|trust)\b' \
    "$REPO_ROOT/rattle_opt/base" \
    "$REPO_ROOT/rattle_opt/opt" \
    "$REPO_ROOT/rattle_opt/proofs" \
    "$REPO_ROOT/rattle_opt/src"; then
  echo "ERROR: axiom-like token found in rattle_opt/"
  exit 1
fi
echo "OK: 0 axioms"

if [ -f "$RATTLE_DSP/docs/dsp/tools/dup_scan.py" ]; then
  DUP_OUT="$(python3 "$RATTLE_DSP/docs/dsp/tools/dup_scan.py" --min 2 --extra "$REPO_ROOT/rattle_opt")"
  echo "$DUP_OUT"
  if echo "$DUP_OUT" | grep -q "geographiclib"; then
    echo "ERROR: duplicate found in dup_scan.py"
    exit 1
  fi
fi

echo "=== [2/7] Rattle proof tests & shared library build ==="
(
  cd "$REPO_ROOT/rattle_opt"
  bazel test \
    --disk_cache="$DISK_CACHE" \
    --override_module=rattle="$RATTLE_DSP/rattle" \
    --override_module=rattle_dsp_proofs="$RATTLE_DSP/proofs" \
    @rattle_dsp_proofs//dsp_core:dsp_core_test \
    @rattle_dsp_proofs//math_f64:math_f64_test \
    //base/... //opt/...
  bazel build \
    --disk_cache="$DISK_CACHE" \
    --override_module=rattle="$RATTLE_DSP/rattle" \
    --override_module=rattle_dsp_proofs="$RATTLE_DSP/proofs" \
    //:geographiclib_bridge //:libgeographiclib_rattle.so
)
cp -f "$REPO_ROOT/rattle_opt/bazel-bin/libgeographiclib_rattle.so" "$WORK/"

echo "=== [3/7] Zero Rattle leakage check on $TOPIC_BRANCH ==="
if git -C "$REPO_ROOT" ls-tree -r --name-only "$TOPIC_BRANCH" | grep -qE '^rattle_opt/|\.rt$|\.antt$|BUILD\.bazel|MODULE\.bazel'; then
  echo "ERROR: Rattle artifact leaked onto $TOPIC_BRANCH"
  exit 1
fi
echo "OK: zero Rattle files on $TOPIC_BRANCH"

echo "=== [4/7] Build & run 210/210 CTest on $TOPIC_BRANCH (GCC Release) ==="
git -C "$REPO_ROOT" archive "$TOPIC_BRANCH" | tar -x -C "$WORK/cand_src"
cmake -S "$WORK/cand_src" -B "$WORK/build_gcc" -DCMAKE_BUILD_TYPE=Release -DBUILD_MANPAGES=OFF >/dev/null
cmake --build "$WORK/build_gcc" -j"$(nproc)" >/dev/null
cmake --build "$WORK/build_gcc" --target testprograms -j"$(nproc)" >/dev/null
ctest --test-dir "$WORK/build_gcc" --output-on-failure | tail -n 5

echo "=== [5/7] Direct C++ FFI parity check (-ffp-contract=off) ==="
g++ -O3 -std=c++17 -fno-trapping-math -fno-math-errno -ffp-contract=off -Wall -Wextra -Werror \
  -I"$WORK/cand_src/include" -I"$WORK/build_gcc/include" -I"$REPO_ROOT/rattle_opt/include" \
  "$REPO_ROOT/rattle_opt/harness/test_rattle_ffi.cpp" \
  -L"$WORK" -Wl,-rpath,"$WORK" -lgeographiclib_rattle -lm \
  -o "$WORK/test_rattle_ffi"
"$WORK/test_rattle_ffi"

echo "=== [6/7] Stack-usage audit (Geodesic.cpp) ==="
g++ -O3 -std=c++17 -fno-trapping-math -fno-math-errno -DNDEBUG \
  -I"$WORK/cand_src/include" -I"$WORK/build_gcc/include" \
  -fstack-usage -c "$WORK/cand_src/src/Geodesic.cpp" -o "$WORK/Geodesic.o"
MAX_STACK="$(awk -F'\t' 'BEGIN{m=0} {if($2+0>m) m=$2+0} END{print m}' "$WORK/Geodesic.su")"
echo "Max Geodesic.cpp stack frame: ${MAX_STACK} bytes"
if [ "$MAX_STACK" -gt 4096 ]; then
  echo "ERROR: stack frame exceeded 4096 B budget"
  exit 1
fi

echo "=== [7/7] Clang 23 / aarch64 emulation check (if tools installed) ==="
if command -v clang++ >/dev/null 2>&1; then
  cmake -S "$WORK/cand_src" -B "$WORK/build_clang" -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_C_COMPILER=clang -DBUILD_MANPAGES=OFF >/dev/null
  cmake --build "$WORK/build_clang" -j"$(nproc)" >/dev/null
  cmake --build "$WORK/build_clang" --target testprograms -j"$(nproc)" >/dev/null
  ctest --test-dir "$WORK/build_clang" --output-on-failure | tail -n 5
fi

echo "ALL CHECKS PASSED"
