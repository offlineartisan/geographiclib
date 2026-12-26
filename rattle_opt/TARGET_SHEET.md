# Target Sheet: `geographiclib/geographiclib`

## 1. Repository & upstream policy

- **Upstream URL:** `https://github.com/geographiclib/geographiclib`
- **Fork URL:** `https://github.com/offlineartisan/geographiclib`
- **Base commit:** `0041dcbd` (`upstream/main`, tag `v2.8`)
- **PR base branch:** `main` (upstream README notes `main` and `devel` are developer branches; `release` is the release branch; all merged GitHub PRs target `main`)
- **License (repo root & target files):**
  - Root `LICENSE.txt`: **MIT License** (`Copyright (c) 2008-2026, Charles Karney`).
  - `include/GeographicLib/Math.hpp`: MIT/X11 License (`Copyright (c) Charles Karney (2008-2024)`).
  - `src/Geodesic.cpp`, `src/GeodesicExact.cpp`, `src/GeodesicLine.cpp`, `src/GeodesicLineExact.cpp`, `src/CassiniSoldner.cpp`, `src/Ellipsoid3.cpp`, `tests/geodtest.cpp`, `tests/signtest.cpp`: MIT/X11 License.
  - **Copyleft check:** Zero copyleft in default (`GEOGRAPHICLIB_PRECISION=2`) or `float`/`long double`/`quad` builds. Note that optional `GEOGRAPHICLIB_PRECISION >= 5` links external GPL/LGPL MPFR C++ (`mpreal.h`, not bundled) and is out of scope for this patch. `rattle-opt` has no copyleft restrictions.
- **AI policy:** None stated (`CONTRIBUTING.md` does not exist; `README.md` has no AI policy). Standard rattlecage AI disclosure applies to any PR.
- **Issue-first rule:** None stated.
- **Language standard & compiler flags (`CMakeLists.txt`):**
  - Requires **C++17** (`set (REQUIRED_COMPILER_FEATURES "cxx_std_17")`), also tested with C++20.
  - Non-MSVC default flags: `-fno-trapping-math -fno-math-errno -Wall -Wextra -Wfloat-conversion` plus `-Werror` (`CONVERT_WARNINGS_TO_ERRORS=ON` in non-release git checkouts).
  - Default `CMAKE_BUILD_TYPE=Release` (`-O3 -DNDEBUG` on GCC/Clang).
  - MSVC: `/W4 /std:c++latest /MP /WX`.
- **Formatter:** None pinned (no `.clang-format` in repo). Match surrounding `Math.hpp` style: 2-space indent, `using std::...;`, `T(...)` casts, concise comments, Doxygen doc blocks.
- **Coding conventions (`include/GeographicLib/Math.hpp`):**
  - Header-only `template<typename T>` static methods inside `class GEOGRAPHICLIB_EXPORT Math`.
  - Uses `using std::fabs;`, `using std::sqrt;`, `using std::hypot;` so ADL works for custom multiprecision types (`boost::multiprecision::float128`, `mpfr::mpreal`).
  - Existing MSVC x86 workaround at `Math.hpp:224-238` (`#if defined(_MSC_VER) && defined(_M_IX86)`) already uses `sqrt(x * x + y * y)` because Win32 `hypot` broke monotonicity on `GeodSolve92`/`GeodSolve93`.
- **Work in flight (upstream PRs):**
  - Open PRs: **0 open pull requests**.
  - Recent closed/merged PRs touching `Math.hpp`:
    - PR #58 (CLOSED 2026-12-03, "Correlate supported hypot based on includes"): maintainer `cffk` confirmed C++17 `std::hypot` is the standard path and Boost workaround is only for old Boost in `GEOGRAPHICLIB_PRECISION == 4`.
    - PR #53 (MERGED 2026-06-22, "Add missing initialization to Math::NaN()").
  - No conflicts with `Math::norm`.

## 2. Intended execution environments & build matrix

| Target / Preset | Hot-Path Backend | Compiler / Arch | Default FP Contraction | Stack Constraints | Verification Method |
|---|---|---|---|---|---|
| Linux x86-64 Release (default) | `Math::norm<double>` inline in `libGeographicLib.so` | GCC 16.2.1 (`-O3 -fno-trapping-math -fno-math-errno -Werror`) | GCC `-ffp-contract=fast` (no `-mfma` by default -> SSE2 `mulsd`/`addsd`/`sqrtsd`) | Default Linux thread stack (8 MB); `Geodesic::GenDirect` max 1088 B | **Run** (native + 210/210 CTest + benchmarks) |
| Linux x86-64 Clang Release | `Math::norm<double>` inline in `libGeographicLib.so` | Clang 23.1.5 (`-O3 -fno-trapping-math -fno-math-errno -Werror`) | Clang `-ffp-contract=on` (no `-mfma` -> SSE2) | Same | **Run** (native + 210/210 CTest + benchmarks) |
| Linux x86-64 ASan+UBSan | `Math::norm<double>` | GCC 16.2.1 (`-fsanitize=address,undefined`) | Same | Same | **Run** (native + 210/210 CTest) |
| Linux x86-64 C++20 | `Math::norm<double>` | GCC 16.2.1 (`-DCMAKE_CXX_STANDARD=20`) | Same | Same | **Run** (native + 210/210 CTest) |
| Linux x86-64 `GEOGRAPHICLIB_PRECISION=1` (`float`) | `Math::norm<float>` | GCC 16.2.1 | Same | Same | **Run** (native build + `Math::norm<float>` unit/parity tests) |
| Linux x86-64 `GEOGRAPHICLIB_PRECISION=3` (`long double`) | `Math::norm<long double>` (untouched `std::hypot` fallback) | GCC 16.2.1 | Same | Same | **Run** (native + CTest) |
| Linux aarch64 (default FP contraction) | `Math::norm<double>` / `<float>` | `zig c++ 0.17.1 -target aarch64-linux-musl -O3` | ON (`fmadd`) | Standard | **Run** (emulated parity via `qemu-aarch64-static`; no timing claims) |
| Linux aarch64 (`-ffp-contract=off`) | `Math::norm<double>` / `<float>` | `zig c++ 0.17.1 -target aarch64-linux-musl -O3 -ffp-contract=off` | OFF | Standard | **Run** (emulated parity via `qemu-aarch64-static`; no timing claims) |
| macOS / Apple Silicon / MSVC Win32 | `Math::norm<double>` | Apple Clang / MSVC | ON on ARM64 | Standard | **Not tested** (no linked hardware run in this session) |

## 3. Configuration options

| Option | Default | Effect on output | Effect on speed or memory | Upstream tests that build it |
|---|---|---|---|---|
| `GEOGRAPHICLIB_PRECISION` | `2` (`double`) | Selects `Math::real` (`1`=float, `2`=double, `3`=long double, `4`=float128, `5`=mpfr) | Precision-dependent speed & memory | Default `2` runs all 210 CTest cases (`testprograms` only built for `PRECISION > 1`) |
| `BUILD_SHARED_LIBS` | `ON` | None | Shared `.so` vs static `.a` | Default `ON` |
| `BUILD_BOTH_LIBS` | `OFF` | None | Builds both shared and static | Optional |
| `CONVERT_WARNINGS_TO_ERRORS` | `ON` (non-release) | None | Build gate (`-Werror`) | Default `ON` in git checkout |
| `CMAKE_BUILD_TYPE` | `Release` | None | `-O3 -DNDEBUG` | Default `Release` |

**Default configuration (headline):** `GEOGRAPHICLIB_PRECISION=2`, `BUILD_SHARED_LIBS=ON`, `CMAKE_BUILD_TYPE=Release`, `CONVERT_WARNINGS_TO_ERRORS=ON`.

## 4. Shipped-build impact truth table

`Math::norm` in `include/GeographicLib/Math.hpp` is an inline header template called directly in the hot paths of:
- `src/Geodesic.cpp` (`GenInverse`, `InverseStart`, `Lambda12`: 9 call sites — executed on every `Geodesic::Inverse` / `GenInverse` call, including inside the Newton-Raphson iteration loop!)
- `src/GeodesicExact.cpp` (9 call sites — executed on every `GeodesicExact::Inverse` / `GenInverse` call)
- `src/GeodesicLine.cpp` (`LineInit`: 2 call sites — executed on every `Geodesic::Direct` / `GeodesicLine` construction)
- `src/GeodesicLineExact.cpp` (`LineInit`: 2 call sites)
- `src/CassiniSoldner.cpp` (1 call site)
- `src/Ellipsoid3.cpp` (1 call site)

No external BLAS/LAPACK or SIMD backend bypasses `Math::norm`. Every shipped non-Win32 build executes `Math::norm` directly. (On Win32 MSVC `_M_IX86`, upstream already used bare `sqrt(x * x + y * y)` without overflow/underflow guards; our safe range-checked fast path preserves exact IEEE overflow/underflow safety everywhere.)

## 5. Numerical & cross-backend API contract

- **Precision regime:** **Regime C** (`IsFinite` / overflow-safe / subnormal-safe / exact special values `±0`, `±Inf`, `NaN`, strict monotonicity in `|x|, |y|`, and `<= 1.0 ULP` error for `h` vs exact `sqrt(x^2 + y^2)`, `<= 1.5 ULP` for normalized `(x/h, y/h)`).
  - For Rattle `base` vs `opt` (`hypot_f64_scalar` vs `hypot_f64_batch_floor` / `norm_f64_batch_opt`): **Regime B** bit-exact `0 ULP` lane-for-lane equivalence (proved under `#![total]`, `proved = True`, 0 axioms).
- **Two references:**
  1. **Previous implementation (compatibility):** Unmodified upstream `Math::norm` calling `std::hypot(x, y)`.
  2. **Independent reference (accuracy):** High-precision `long double` / `__float128` (`sqrtq((__float128)x * x + (__float128)y * y)`) exact 2-vector norm without GeographicLib's or our code.
- **Range bounds derivation (IEEE-754 binary64 and binary32):**
  - For `double` (`binary64`, normal exponents `[-1022, 1023]`, 53-bit significand):
    - Upper bound `hi = 0x1p500` (`2^500`): `x^2 + y^2 <= 2 * 2^1000 = 2^1001 < 2^1024`, zero overflow risk.
    - Lower bound `lo = 0x1p-480` (`2^-480`): if `max(|x|, |y|) >= 2^-480`, then any `min` large enough to affect `max^2 + min^2` (`min >= 2^-27 * max >= 2^-507`) satisfies `min^2 >= 2^-1014 > 2^-1022` (strictly normal, zero subnormal rounding loss!). If `min < 2^-511`, `min^2 / max^2 < 2^-1022 / 2^-960 = 2^-62 << 2^-54`, below the rounding bit of `max^2`.
    - Condition `ax <= hi && ay <= hi && (ax >= lo || ay >= lo)` evaluates `false` for `NaN`, `±Inf`, values `> 2^500`, and pairs with both `|x|, |y| < 2^-480` (including `(±0, ±0)`), routing all edge cases to `std::hypot(x, y)`.
  - For `float` (`binary32`, normal exponents `[-126, 127]`, 24-bit significand):
    - Upper bound `hi = 0x1p60f` (`2^60`): `x^2 + y^2 <= 2^121 < 2^128`.
    - Lower bound `lo = 0x1p-48f` (`2^-48`): any contributing `min >= 2^-13 * max >= 2^-61` has `min^2 >= 2^-122 > 2^-126` (strictly normal).
  - For `long double`, `float128`, `mpreal`, or any other `T`: untouched `using std::hypot; T h = hypot(x, y);` path.
  - Monotonicity: On the fast path, `x * x`, `y * y`, `+`, and `std::sqrt` are all monotone non-decreasing in `|x|, |y|`, satisfying `GeodSolve92`/`GeodSolve93`.

## 6. Stack frame budget

Baseline `g++ -O3 -std=c++17 -fno-trapping-math -fno-math-errno -DNDEBUG -fstack-usage` on touched/caller TUs:
- `src/Geodesic.cpp`: max frame `Geodesic::GenDirect` = **1088 B**, `Geodesic::GenInverse` = **608 B**, `InverseStart` = **304 B**, `Lambda12` = **288 B**.
- `src/GeodesicExact.cpp`: max frame `GeodesicExact::GenInverse` = **672 B**, `GenDirect` = **560 B**.
- `src/GeodesicLine.cpp`: max frame `GeodesicLine::GenPosition` = **304 B**, `LineInit` = **160 B**.
- **Budget:** Hard fail if any frame grows by `> 32 KB` or any wrapper exceeds `4 KB`; warn if any frame grows by `> 8 KB`. Expected delta for `Math::norm`: ~0 B (pure register SSE2 ops).

## 7. Role of Rattle on each target

- **x86-64 Linux (`rattle_opt/` on branch `rattle-opt`):** Proved Rattle kernels (`geographiclib_base` and `geographiclib_opt`, `#![total]`, `proved = True`, 0 axioms, reusing `@rattle_dsp_proofs//math_f64` and `@rattle_dsp_proofs//dsp_core`) compiled to `libgeographiclib_rattle.so` and verified via direct C++ FFI parity & benchmark harness.
- **All shipped targets (x86-64, ARM64, macOS, Windows):** Clean, idiomatic, zero-Rattle C++17 patch in `include/GeographicLib/Math.hpp` on topic branch `perf/math-norm-fast-hypot`. Rattle proofs cover the x86-64 Linux Rattle kernels only, never the native C++ patch.
