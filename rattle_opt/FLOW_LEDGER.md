# Flow Ledger: `geographiclib/geographiclib`

## Session & Repository Metadata

- **Repository:** `geographiclib/geographiclib` (fork: `offlineartisan/geographiclib`)
- **Upstream base commit:** `0041dcbd` (`upstream/main`, tag `v2.8`)
- **License (root & target files):** MIT License (`LICENSE.txt`, `include/GeographicLib/Math.hpp`, `src/Geodesic*.cpp`, `tests/*.cpp`). No copyleft in touched files or default builds. `rattle-opt` has no copyleft restriction.
- **AI policy:** None stated.
- **Issue-first rule:** None stated.
- **Base branch & template:** `main`, no PR template.
- **Tests / hardware rules:** 210/210 CTest suite (`--target testprograms` required to build `geodtest`, `signtest`, `polygontest`, `intersecttest`), `CONVERT_WARNINGS_TO_ERRORS=ON` (`-Werror`). No special hardware requirement.
- **Open & recent PRs:** 0 open PRs. Recent PR #58 (closed, Boost `hypot` 3-arg check) confirmed C++17 `std::hypot` is standard; no conflict with `Math::norm`.
- **Host machine:** Linux x86-64, AMD Ryzen 9 7900X3D 12-Core Processor (AVX2, FMA, AVX-512), GCC 16.2.1, Clang 23.1.5, Zig 0.17.1, `qemu-aarch64-static`.

## Stage 1: Baseline Oracle & Target Sheet

- **Baseline build (`g++ 16.2.1`, `-O3 -DNDEBUG -fno-trapping-math -fno-math-errno -Wall -Wextra -Wfloat-conversion -Werror`):**
  - 210/210 CTest tests PASS (`0.35 s`).
- **Baseline `-fstack-usage` (`Geodesic.cpp` / `GeodesicExact.cpp` / `GeodesicLine.cpp`):**
  - `Geodesic::GenDirect`: 1088 B
  - `Geodesic::GenInverse`: 608 B
  - `Geodesic::InverseStart`: 304 B
  - `Geodesic::Lambda12`: 288 B
  - `GeodesicExact::GenInverse`: 672 B
  - `GeodesicLine::LineInit`: 160 B
- **Jev / `dsp_core` proof reuse audit:**
  - `scout` matched `@rattle_dsp_proofs//math_f64::{hypot_f64_scalar, hypot_core_fma_f64x4, hypot_f64_batch_floor}` and `@rattle_dsp_proofs//dsp_core::{sqrt64_total, div64, mul64, load_f64x4, store_f64x4}` directly (Jev cov=2.13, family=`math_f64_transcendental`, p=0.98).
  - All Rattle crates reuse these directly with **0 duplicates**.

## Stage 2 & 3: Proved Rattle Kernels (`rattle-base` & `rattle-opt`)

*(To be populated upon `bazel test` / `bazel build` completion)*

## Stage 4: Native C++ Backport (`perf/math-norm-fast-hypot`)

*(To be populated upon implementation and multi-target verification)*
