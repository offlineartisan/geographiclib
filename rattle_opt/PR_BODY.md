> **AI disclosure:** AI agents wrote this patch, its tests and this description, working under my direction.

Callers of `Math::norm`, `Geodesic::Inverse`, and `Geodesic::Direct` spend time in `std::hypot` even though almost all inputs are unit-scale trigonometric values that cannot overflow or underflow. Adding a range-checked `std::sqrt(x * x + y * y)` fast path for IEEE-754 `double` and `float` speeds up `Math::norm` by 1.99x (GCC) / 1.95x (Clang) and speeds up end-to-end `Geodesic::Inverse` by 1.10x (GCC) / 1.21x (Clang) on Linux x86-64.

## What users get

Measured on Linux x86-64 (AMD Ryzen 9 7900X3D, pinned to CPU 0 via `taskset -c 0`, median of 25 rounds after 5 warm-up rounds) in the default Release configuration (`GEOGRAPHICLIB_PRECISION=2`, `BUILD_SHARED_LIBS=ON`, `-O3 -DNDEBUG -fno-trapping-math -fno-math-errno`):

| Workload | Compiler | Before (µs) | After (µs) | Speedup |
|---|---|---:|---:|---:|
| `Math::norm` (131,072 normal pairs) | GCC 16.2.1 | 1039.03 | 521.52 | 1.99x |
| `Geodesic::Inverse` (2,000 WGS84 pairs) | GCC 16.2.1 | 1876.34 | 1706.10 | 1.10x |
| `Geodesic::Direct` (2,000 WGS84 pairs) | GCC 16.2.1 | 750.65 | 723.57 | 1.04x |
| `GeodesicExact::Inverse` (2,000 WGS84 pairs) | GCC 16.2.1 | 7903.73 | 7797.93 | 1.01x |
| `Math::norm` (131,072 normal pairs) | Clang 23.1.5 | 1018.86 | 522.65 | 1.95x |
| `Geodesic::Inverse` (2,000 WGS84 pairs) | Clang 23.1.5 | 1718.95 | 1424.02 | 1.21x |
| `Geodesic::Direct` (2,000 WGS84 pairs) | Clang 23.1.5 | 698.71 | 660.50 | 1.06x |
| `GeodesicExact::Inverse` (2,000 WGS84 pairs) | Clang 23.1.5 | 7022.67 | 6959.51 | 1.01x |

Who sees no change:
- Builds targeting `long double` (`GEOGRAPHICLIB_PRECISION=3`), quad (`4`), or arbitrary precision (`>= 5`) continue to call `std::hypot` directly.
- MSVC Win32 (`_MSC_VER && _M_IX86`) keeps its existing `sqrt(x * x + y * y)` path.
- Inputs outside `[2^-480, 2^500]` (`double`) or `[2^-48, 2^60]` (`float`), as well as `±0`, `±Inf`, and `NaN`, fall back to `std::hypot(x, y)`.

Cost (GCC 16.2.1 `-O3`):
- Minimal linked binary calling `Math::norm`: `.text` grows from 1,664 to 1,756 bytes (+92 bytes), with 0 new runtime helper symbols in `nm -u`.
- Shared library `libGeographicLib.so`: `.text` grows from 1,058,421 to 1,061,373 bytes (+2,952 bytes, +0.28% across all inline call sites).
- Stack usage (`-fstack-usage`): `Geodesic::GenDirect` 1088 B (+0 B), `Geodesic::GenInverse` 608 B (+0 B), `Geodesic::InverseStart` 304 -> 336 B (+32 B), `Geodesic::Lambda12` 288 B (+0 B), `GeodesicExact::GenInverse` 672 -> 656 B (-16 B), `GeodesicLine::LineInit` 160 -> 176 B (+16 B).
- Code delta: +33/-1 lines in `include/GeographicLib/Math.hpp` and +100 lines of unit tests in `tests/signtest.cpp`.

## What changed

- `include/GeographicLib/Math.hpp`: In `Math::norm(T& x, T& y)`, added `if constexpr` fast paths for IEEE-754 `double` and `float` that compute `std::sqrt(x * x + y * y)` when `max(|x|, |y|)` lies in `[2^-480, 2^500]` (`double`) or `[2^-48, 2^60]` (`float`), and fall back to `std::hypot(x, y)` otherwise. These bounds prevent both squaring overflow (`2 * (2^500)^2 = 2^1001 < 2^1024`) and subnormal rounding loss on any contributing smaller component (`min >= 2^-27 * max >= 2^-507` gives `min^2 >= 2^-1014 > 2^-1022`). Because `x*x`, `y*y`, `+`, and `std::sqrt` are monotone in `|x|` and `|y|`, this preserves the monotonicity checked by `GeodSolve92` and `GeodSolve93`. Callers reaching `Math::norm`: `Geodesic` (`GenInverse`, `InverseStart`, `Lambda12`), `GeodesicExact`, `GeodesicLine`, `GeodesicLineExact`, `CassiniSoldner`, and `Ellipsoid3`.
- `tests/signtest.cpp`: Added unit tests for `Math::norm<double>` and `Math::norm<float>` covering normal values, the `GeodSolve92`/`GeodSolve93` monotonicity pair, values just below/at/above both thresholds, overflow/underflow extremes, signed zeros, `±Inf`, and `NaN`.

## Testing

> **Parity scope:** "0 ULP" and exact fallback wording here means our tests found no differences on x86-64 Linux and `qemu-aarch64-static`, with the compilers and flags we used. We have not tested other architectures or real ARM hardware.

Commands to rerun:
```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
cmake --build build --target testprograms -j
ctest --test-dir build --output-on-failure
```

Targets and configurations tested:
- Linux x86-64 GCC 16.2.1 (`-O3 -Werror`, `GEOGRAPHICLIB_PRECISION=2`, C++17): **run**, 210/210 CTest passed.
- Linux x86-64 Clang 23.1.5 (`-O3 -Werror`, `GEOGRAPHICLIB_PRECISION=2`, C++17): **run**, 210/210 CTest passed.
- Linux x86-64 GCC 16.2.1 ASan+UBSan (`-fsanitize=address,undefined`): **run**, 210/210 CTest passed.
- Linux x86-64 GCC 16.2.1 C++20 (`-DCMAKE_CXX_STANDARD=20`): **run**, 210/210 CTest passed.
- Linux x86-64 GCC 16.2.1 `GEOGRAPHICLIB_PRECISION=3` (`long double`): **run**, 210/210 CTest passed.
- Linux x86-64 GCC 16.2.1 `GEOGRAPHICLIB_PRECISION=1` (`float`): **compiled**, with `Math::norm<float>` unit and parity tests **run**.
- Linux aarch64 via `zig c++ 0.17.1 -target aarch64-linux-musl -O3` (default FP contraction and `-ffp-contract=off`) under `qemu-aarch64-static`: **run**, 4,576 test pairs passed with 0 fallback mismatches, 0 special-value mismatches, and max error 2 ULP vs `long double` reference.
- macOS / Apple Silicon / MSVC Windows: **not tested**.

Accuracy and compatibility over 13,401 `double` pairs (special values, threshold boundaries, 10,000 normal random, 2,000 wide-exponent random):
- Outside `[2^-480, 2^500]` and on all special values (`±0`, `±Inf`, `NaN`): 0 differences vs `std::hypot`.
- Inside `[2^-480, 2^500]`: 1,829 of 13,401 normalized pairs differed from `std::hypot` by at most 2 ULP (459 closer to an 80-bit `long double` reference, 1,370 farther, 0 ties). Maximum error vs the `long double` reference was 2 ULP (at most 1 ULP from `sqrt(x*x+y*y)` plus 0.5 ULP from division). Worst observed difference: `x = -0.058238094376879435`, `y = -0.53538834643535949` gave `(-0.10813939357100681, -0.99413574101230995)` vs `std::hypot` `(-0.10813939357100683, -0.99413574101231017)` and `long double` reference `(-0.10813939357100683, -0.99413574101231006)`.

## Proof

> **Proof scope:** the proofs cover our separate Rattle kernels, not this patch.

Separate x86-64 Linux Rattle kernels (`geographiclib_base` and `geographiclib_opt`, kept on a local `rattle-opt` branch and not published in this PR) model `hypot`, overflow-safe 2-vector normalization, and the `[2^-480, 2^500]` fast path using `@rattle_dsp_proofs//math_f64` and `@rattle_dsp_proofs//dsp_core`. They prove total termination (`#![total]`), absence of panics, and 0-ULP lane-for-lane equivalence between the scalar and AVX2 `f64x4` kernels with 0 axioms, checked by:
```sh
bazel test @rattle_dsp_proofs//dsp_core:dsp_core_test @rattle_dsp_proofs//math_f64:math_f64_test //base/... //opt/...
```
