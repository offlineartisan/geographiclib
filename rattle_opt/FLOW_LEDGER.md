# Flow Ledger: `geographiclib/geographiclib`

## Session & Repository Metadata

- **Repository:** `geographiclib/geographiclib` (fork: `offlineartisan/geographiclib`)
- **Upstream base commit:** `0041dcbd` (`upstream/main`, tag `v2.8`)
- **Native topic branch:** `perf/math-norm-fast-hypot` (commit `9f9035fb`, zero Rattle files)
- **License (root & target files):** MIT License (`LICENSE.txt`, `include/GeographicLib/Math.hpp`, `src/Geodesic*.cpp`, `tests/*.cpp`). No copyleft in touched files or default builds (`rattle-opt` has no copyleft restrictions).
- **AI policy:** None stated.
- **Issue-first rule:** None stated.
- **Base branch & template:** `main`, no PR template.
- **Tests / hardware rules:** 210/210 CTest suite (`--target testprograms` required to build `geodtest`, `signtest`, `polygontest`, `intersecttest`), `CONVERT_WARNINGS_TO_ERRORS=ON` (`-Werror`). No special hardware requirement.
- **Open & recent PRs:** 0 open PRs. Recent closed PR #58 (Boost 3-arg `hypot`) confirmed C++17 `std::hypot` is standard; no conflict with `Math::norm`.
- **Host machine:** Linux x86-64, AMD Ryzen 9 7900X3D 12-Core Processor (AVX2, FMA, AVX-512), GCC 16.2.1, Clang 23.1.5, Zig 0.17.1, `qemu-aarch64-static`.

---

## Stage 1: Baseline Oracle, Target Sheet & Proof Reuse

- **Baseline build (`g++ 16.2.1`, `-O3 -DNDEBUG -fno-trapping-math -fno-math-errno -Wall -Wextra -Wfloat-conversion -Werror`):**
  - 210/210 CTest tests PASS (`0.35 s`).
- **Baseline oracle digest (`test_rattle_ffi.cpp`, 13,401 `double` pairs: specials, threshold boundaries, 10,000 normal random, 2,000 wide-exponent random):**
  - `fnv64 = 0xaaa9f4ea623ce85a`, `max_ulp_vs_ref = 1` (normal range vs 80-bit `long double` `std::hypot`).
- **Jev / `dsp_core` proof reuse:**
  - Scout matched `@rattle_dsp_proofs//math_f64::{hypot_f64_scalar, hypot_f64_batch_scalar, hypot_f64_batch_floor, hypot_core_fma_f64x4}` and `@rattle_dsp_proofs//dsp_core::{add64, mul64, div64, sqrt64_total, load_f64x4, store_f64x4}` (Jev cov=2.13, family=`math_f64_transcendental`, p=0.98).
  - `dup_scan.py --min 2 --extra rattle_opt`: **0 duplicates**.

---

## Stage 2 & 3: Proved Rattle Kernels (`rattle-base` & `rattle-opt`)

- **Proved crates (`#![total]`, `proved = True`, 0 axioms, 0 duplicates):**
  - `@rattle_dsp_proofs//dsp_core:dsp_core_test` — PASSED
  - `@rattle_dsp_proofs//math_f64:math_f64_test` — PASSED
  - `//base:geographiclib_base_test` — PASSED (`hypot_scalar_base`, `hypot_fast_scalar_base`, `norm2_scalar_base`, `norm2_fast_scalar_base`, `hypot_batch_base`, `norm2_batch_base`, `norm2_fast_batch_base`)
  - `//opt:geographiclib_opt_test` — PASSED (`hypot_batch_opt`, `norm2_batch_opt`, `norm2_fast_batch_opt`, each proved 0-ULP lane-for-lane identical to its `geographiclib_base` counterpart)
  - `//:geographiclib_bridge` & `//:libgeographiclib_rattle.so` — BUILT & PROVED
- **Axiom audit:** `0` axioms across `base/`, `opt/`, `proofs/`, `src/`.
- **Rattle planted-bug check:** Corrupting upper threshold `0x5f30_0000_0000_0000` (`2^500`) -> `0x5f20_0000_0000_0000` (`2^499`) in `rattle_opt/opt/src/lib.rt` was rejected by `bazel test //opt/...` (`the two types differ only where one has 500 (expected) and the other has 499 (found)`), and restored to green.
- **Codegen audit (`objdump -d libgeographiclib_rattle.so`):**
  - All 6 C ABI symbols exported (`geographiclib_rattle_{hypot,norm2,norm2_fast}_batch_{base,opt}`).
  - `0` `ud2` traps in all exported `_opt` kernels; hardware `vfmadd231sd`/`vsqrtpd`/`vdivpd` emitted.
- **Direct C++ FFI parity (`test_rattle_ffi.cpp`, `-ffp-contract=off`, 13,401 `double` pairs):**
  - `rattle_base` vs `rattle_opt`: **0 mismatches** (0 ULP across all 3 pairs of exported functions).
  - Patched native `Math::norm<double>` vs `geographiclib_rattle_norm2_fast_batch_opt` on normal range `[2^-480, 2^500]`: **0 diffs (0 ULP)**.

---

## Stage 4: Native C++ Backport (`perf/math-norm-fast-hypot`)

### Optimization Triage
- **Bucket A (shipped in `include/GeographicLib/Math.hpp`):** Safe normal-range fast path for `Math::norm<double>` (`max(|x|, |y|) in [2^-480, 2^500]`) and `Math::norm<float>` (`[2^-48, 2^60]`) computing `std::sqrt(x * x + y * y)` inline with `std::hypot(x, y)` fallback for extreme exponents, zero, `Inf`, and `NaN`, leaving `long double`, `float128`, and `mpreal` untouched.
- **Bucket B (Rattle-only):** 8-wide AVX2 `f64x4` batch vectorization (`norm2_fast_batch_opt`, 1.01 ns/call) requires a batch array API, whereas GeographicLib calls `Math::norm(T&, T&)` on single 2-vectors inside scalar geodesic iteration loops.

### Constant Derivation
- **binary64 (`double`):**
  - `hi = 0x1p500` (`2^500`): `x^2 + y^2 <= 2 * 2^1000 = 2^1001 < 2^1024`, zero overflow.
  - `lo = 0x1p-480` (`2^-480`): if `max(|x|, |y|) >= 2^-480`, any `min` contributing to `max^2 + min^2` (`min >= 2^-27 * max >= 2^-507`) satisfies `min^2 >= 2^-1014 > 2^-1022` (normal, zero subnormal precision loss). Any `min < 2^-511` has `min^2 / max^2 < 2^-62 << 2^-54`.
- **binary32 (`float`):**
  - `hi = 0x1p60f` (`2^60`): `x^2 + y^2 <= 2^121 < 2^128`.
  - `lo = 0x1p-48f` (`2^-48`): any contributing `min >= 2^-13 * max >= 2^-61` has `min^2 >= 2^-122 > 2^-126`.

### Two-Reference Compatibility & Accuracy (`test_rattle_ffi.cpp`, 13,401 `double` & 400 `float` pairs)
- **Compatibility vs previous `std::hypot` (`double`):**
  - Out-of-range / special values (`±0`, `±Inf`, `NaN`, `< 2^-480`, `> 2^500`): **0 diffs** (exact fallback to `std::hypot`).
  - Normal range `[2^-480, 2^500]`: `1,829 / 13,401` outputs differed by at most **2 ULP** (`459` closer to 80-bit `long double` reference, `1,370` farther, `0` ties).
  - Worst case `[1449]`: `x = -0.058238094376879435`, `y = -0.53538834643535949`:
    - previous (`std::hypot`): `(-0.10813939357100683, -0.99413574101231017)`
    - patched (`Math::norm`):  `(-0.10813939357100681, -0.99413574101230995)`
    - independent (`long double` ref): `(-0.10813939357100683, -0.99413574101231006)`
- **Accuracy vs independent `long double` reference:** `max_ulp_vs_ref = 2` on normalized `(x/h, y/h)` (`<= 1 ULP` on `h` + `<= 0.5 ULP` on division); `float`: `6 / 400` diffs vs `std::hypot`, `max_ulp_vs_ref = 1` vs `double` reference.

### Pinned CPU-0 Multi-Arm Benchmark (AMD Ryzen 9 7900X3D, Linux x86-64, `taskset -c 0`, 25 rounds after 5 warm-up rounds)

Default flags: `-O3 -DNDEBUG -fno-trapping-math -fno-math-errno` (`GEOGRAPHICLIB_PRECISION=2`, `BUILD_SHARED_LIBS=ON`).
Workloads: `Math::norm` = 4096 × 32 = 131,072 normal pairs; `Geodesic::Inverse`, `Geodesic::Direct`, `GeodesicExact::Inverse` = 2,000 deterministic global WGS84 pairs.

#### GCC 16.2.1 (default Release)

| Workload / Arm | Upstream Shipped (µs) | Patched / Arm (µs) | Per-call (ns) | Speedup vs Shipped |
|---|---:|---:|---:|---:|
| `Math::norm` (native backport) | 1039.03 | **521.52** | 7.93 -> **3.98** | **1.99x** (-49.8%) |
| `Math::norm` (`rattle_fast_base` FFI, scalar) | 1039.03 | 436.88 | 3.33 | 2.38x |
| `Math::norm` (`rattle_fast_opt` FFI, AVX2 `f64x4`) | 1039.03 | 134.28 | 1.02 | 7.74x (batch ceiling) |
| `Math::norm` (`rattle_norm2_opt` FFI, AVX2 FMA `hypot`) | 1039.03 | 166.83 | 1.27 | 6.23x (batch ceiling) |
| `Geodesic::Inverse` (end-to-end, WGS84) | 1876.34 | **1706.10** | 938.2 -> **853.0** | **1.10x** (-9.1%) |
| `Geodesic::Direct` (end-to-end, WGS84) | 750.65 | **723.57** | 375.3 -> **361.8** | **1.04x** (-3.6%) |
| `GeodesicExact::Inverse` (end-to-end, WGS84) | 7903.73 | **7797.93** | 3951.9 -> **3899.0** | **1.01x** (-1.3%) |

#### Clang 23.1.5 (default Release)

| Workload / Arm | Upstream Shipped (µs) | Patched (µs) | Per-call (ns) | Speedup vs Shipped |
|---|---:|---:|---:|---:|
| `Math::norm` (native backport) | 1018.86 | **522.65** | 7.77 -> **3.99** | **1.95x** (-48.7%) |
| `Geodesic::Inverse` (end-to-end, WGS84) | 1718.95 | **1424.02** | 859.5 -> **712.0** | **1.21x** (-17.2%) |
| `Geodesic::Direct` (end-to-end, WGS84) | 698.71 | **660.50** | 349.4 -> **330.3** | **1.06x** (-5.5%) |
| `GeodesicExact::Inverse` (end-to-end, WGS84) | 7022.67 | **6959.51** | 3511.3 -> **3479.8** | **1.01x** (-0.9%) |

### Complete Cost Audit (GCC 16.2.1 `-O3`)
- **Minimal linked program calling `Math::norm`:** `text` 1,664 -> 1,756 B (**+92 B**), `data` +0 B, `bss` +0 B.
- **Runtime helpers (`nm -u` diff on minimal linked binary):** **0** new symbols.
- **Shared library `libGeographicLib.so`:** `text` 1,058,421 -> 1,061,373 B (**+2,952 B**, +0.28% across ~24 inline call sites).
- **Stack frames (`-fstack-usage`):**
  - `Geodesic::GenDirect`: 1088 -> 1088 B (`+0 B`)
  - `Geodesic::GenInverse`: 608 -> 608 B (`+0 B`)
  - `Geodesic::InverseStart`: 304 -> 336 B (`+32 B`)
  - `Geodesic::Lambda12`: 288 -> 288 B (`+0 B`)
  - `GeodesicExact::GenInverse`: 672 -> 656 B (`-16 B`)
  - `GeodesicLine::LineInit`: 160 -> 176 B (`+16 B`)
- **Maintenance:** +33/-1 LoC in `include/GeographicLib/Math.hpp`, +100 LoC unit tests in `tests/signtest.cpp`; zero new build options or dependencies.

### Native Planted-Bug Checks (`tests/signtest.cpp`)
All 5 planted mutations in `include/GeographicLib/Math.hpp` caused `signtest` to fail (RED) and returned to GREEN upon restoration:
1. `hi_overflow` (`0x1p500` -> `0x1p1020`): CAUGHT by `signtest`
2. `lo_underflow` (`0x1p-480` -> `0x1p-1020`): CAUGHT by `signtest`
3. `sqrt_corrupt` (`sqrt(x*x + y*y)` -> `sqrt(x*x + y*y + 1e-6)`): CAUGHT by `signtest`
4. `fallback_corrupt` (`hypot(x, y)` -> `x + y`): CAUGHT by `signtest`
5. `f32_hi_overflow` (`0x1p60f` -> `0x1p120f`): CAUGHT by `signtest`

### Multi-Target & Configuration Verification Matrix
- GCC 16.2.1 Release (`GEOGRAPHICLIB_PRECISION=2`, `-Werror`): **Run** — 210/210 CTest PASS
- Clang 23.1.5 Release (`GEOGRAPHICLIB_PRECISION=2`, `-Werror`): **Run** — 210/210 CTest PASS
- GCC 16.2.1 ASan+UBSan (`-fsanitize=address,undefined`): **Run** — 210/210 CTest PASS
- GCC 16.2.1 C++20 (`-DCMAKE_CXX_STANDARD=20`): **Run** — 210/210 CTest PASS
- GCC 16.2.1 `GEOGRAPHICLIB_PRECISION=1` (`float`): **Run** (compiled + `Math::norm<float>` tested in `signtest` & `test_rattle_ffi`)
- GCC 16.2.1 `GEOGRAPHICLIB_PRECISION=3` (`long double`): **Run** — 210/210 CTest PASS
- `zig c++ 0.17.1 -target aarch64-linux-musl -O3` + `qemu-aarch64-static` (default FP contraction ON): **Run** — 4,576 pairs, `fallback_mismatches=0`, `special_mismatches=0`, `max_ulp_ref=2` (correctness only; no ARM timing claimed)
- `zig c++ 0.17.1 -target aarch64-linux-musl -O3 -ffp-contract=off` + `qemu-aarch64-static`: **Run** — 4,576 pairs, `fallback_mismatches=0`, `special_mismatches=0`, `max_ulp_ref=2`
- Real ARM64 / macOS / MSVC hardware: **Not tested**
