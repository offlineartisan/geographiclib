#include <GeographicLib/Geodesic.hpp>
#include <GeographicLib/GeodesicExact.hpp>
#include <GeographicLib/Math.hpp>
#include "geographiclib_rattle.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

using GeographicLib::Geodesic;
using GeographicLib::GeodesicExact;
using GeographicLib::Math;

static double median_ns(std::vector<double> &v) {
  std::sort(v.begin(), v.end());
  size_t m = v.size() / 2;
  return (v.size() % 2 == 1) ? v[m] : 0.5 * (v[m - 1] + v[m]);
}

template <typename Fn>
static double bench_median_us(int warmup, int rounds, Fn &&fn) {
  for (int i = 0; i < warmup; ++i) fn();
  std::vector<double> times;
  times.reserve(static_cast<size_t>(rounds));
  for (int i = 0; i < rounds; ++i) {
    auto t0 = std::chrono::steady_clock::now();
    fn();
    auto t1 = std::chrono::steady_clock::now();
    double us = std::chrono::duration<double, std::micro>(t1 - t0).count();
    times.push_back(us);
  }
  return median_ns(times);
}

int main() {
  const size_t N = 4096;
  std::vector<double> x(N), y(N), ox(N), oy(N), h(N);

  uint64_t rng = 0x123456789abcdef0ULL;
  auto next_u64 = [&]() -> uint64_t {
    rng ^= rng >> 12;
    rng ^= rng << 25;
    rng ^= rng >> 27;
    return rng * 0x2545F4914F6CDD1DULL;
  };
  auto next_f64 = [&]() -> double {
    return static_cast<double>(next_u64() >> 11) * (1.0 / 9007199254740992.0);
  };

  for (size_t i = 0; i < N; ++i) {
    double ang = (next_f64() * 2.0 - 1.0) * 3.14159265358979323846;
    double r = 0.5 + next_f64();
    x[i] = r * std::sin(ang);
    y[i] = r * std::cos(ang);
  }

  volatile double sink = 0.0;
  const int warmup = 5;
  const int rounds = 25;

  double t_std_hypot_norm = bench_median_us(warmup, rounds, [&]() {
    for (int rep = 0; rep < 32; ++rep) {
      for (size_t i = 0; i < N; ++i) {
        double a = x[i], b = y[i];
        double d = std::hypot(a, b);
        ox[i] = a / d;
        oy[i] = b / d;
      }
    }
    sink = ox[N - 1] + oy[N - 1];
  });

  double t_math_norm = bench_median_us(warmup, rounds, [&]() {
    for (int rep = 0; rep < 32; ++rep) {
      for (size_t i = 0; i < N; ++i) {
        double a = x[i], b = y[i];
        Math::norm(a, b);
        ox[i] = a;
        oy[i] = b;
      }
    }
    sink = ox[N - 1] + oy[N - 1];
  });

  double t_rattle_hypot_base = bench_median_us(warmup, rounds, [&]() {
    for (int rep = 0; rep < 32; ++rep) {
      geographiclib_rattle_hypot_batch_base(x.data(), N, y.data(), N, h.data(), N);
    }
    sink = h[N - 1];
  });

  double t_rattle_hypot_opt = bench_median_us(warmup, rounds, [&]() {
    for (int rep = 0; rep < 32; ++rep) {
      geographiclib_rattle_hypot_batch_opt(x.data(), N, y.data(), N, h.data(), N);
    }
    sink = h[N - 1];
  });

  double t_rattle_norm_base = bench_median_us(warmup, rounds, [&]() {
    for (int rep = 0; rep < 32; ++rep) {
      geographiclib_rattle_norm2_batch_base(x.data(), N, y.data(), N, ox.data(), N, oy.data(), N);
    }
    sink = ox[N - 1] + oy[N - 1];
  });

  double t_rattle_norm_opt = bench_median_us(warmup, rounds, [&]() {
    for (int rep = 0; rep < 32; ++rep) {
      geographiclib_rattle_norm2_batch_opt(x.data(), N, y.data(), N, ox.data(), N, oy.data(), N);
    }
    sink = ox[N - 1] + oy[N - 1];
  });

  double t_rattle_fast_base = bench_median_us(warmup, rounds, [&]() {
    for (int rep = 0; rep < 32; ++rep) {
      geographiclib_rattle_norm2_fast_batch_base(x.data(), N, y.data(), N, ox.data(), N, oy.data(), N);
    }
    sink = ox[N - 1] + oy[N - 1];
  });

  double t_rattle_fast_opt = bench_median_us(warmup, rounds, [&]() {
    for (int rep = 0; rep < 32; ++rep) {
      geographiclib_rattle_norm2_fast_batch_opt(x.data(), N, y.data(), N, ox.data(), N, oy.data(), N);
    }
    sink = ox[N - 1] + oy[N - 1];
  });

  // End-to-end Geodesic::Inverse, Geodesic::Direct, GeodesicExact::Inverse (2000 pairs)
  const size_t NG = 2000;
  std::vector<double> lat1(NG), lon1(NG), lat2(NG), lon2(NG), azi1(NG), s12_in(NG);
  for (size_t i = 0; i < NG; ++i) {
    lat1[i] = (next_f64() * 2.0 - 1.0) * 89.0;
    lon1[i] = (next_f64() * 2.0 - 1.0) * 180.0;
    lat2[i] = (next_f64() * 2.0 - 1.0) * 89.0;
    lon2[i] = (next_f64() * 2.0 - 1.0) * 180.0;
    azi1[i] = (next_f64() * 2.0 - 1.0) * 180.0;
    s12_in[i] = next_f64() * 19.5e6;
  }

  const Geodesic &geod = Geodesic::WGS84();
  const GeodesicExact &geodex = GeodesicExact::WGS84();

  double t_geod_inv = bench_median_us(warmup, rounds, [&]() {
    double acc = 0.0;
    for (size_t i = 0; i < NG; ++i) {
      double s12, a1, a2;
      geod.Inverse(lat1[i], lon1[i], lat2[i], lon2[i], s12, a1, a2);
      acc += s12 + a1 + a2;
    }
    sink = acc;
  });

  double t_geod_dir = bench_median_us(warmup, rounds, [&]() {
    double acc = 0.0;
    for (size_t i = 0; i < NG; ++i) {
      double lt2, ln2, a2;
      geod.Direct(lat1[i], lon1[i], azi1[i], s12_in[i], lt2, ln2, a2);
      acc += lt2 + ln2 + a2;
    }
    sink = acc;
  });

  double t_geodex_inv = bench_median_us(warmup, rounds, [&]() {
    double acc = 0.0;
    for (size_t i = 0; i < NG; ++i) {
      double s12, a1, a2;
      geodex.Inverse(lat1[i], lon1[i], lat2[i], lon2[i], s12, a1, a2);
      acc += s12 + a1 + a2;
    }
    sink = acc;
  });

  std::printf("BENCH (median us, 25 rounds, N_norm=%zu x32 = %zu calls, N_geod=%zu):\n",
              N, N * 32, NG);
  std::printf("  std_hypot_norm        : %8.2f us (%.2f ns/call)\n", t_std_hypot_norm, t_std_hypot_norm * 1000.0 / (N * 32));
  std::printf("  Math_norm_live        : %8.2f us (%.2f ns/call)\n", t_math_norm, t_math_norm * 1000.0 / (N * 32));
  std::printf("  rattle_hypot_base     : %8.2f us (%.2f ns/call)\n", t_rattle_hypot_base, t_rattle_hypot_base * 1000.0 / (N * 32));
  std::printf("  rattle_hypot_opt_avx2 : %8.2f us (%.2f ns/call)\n", t_rattle_hypot_opt, t_rattle_hypot_opt * 1000.0 / (N * 32));
  std::printf("  rattle_norm2_base     : %8.2f us (%.2f ns/call)\n", t_rattle_norm_base, t_rattle_norm_base * 1000.0 / (N * 32));
  std::printf("  rattle_norm2_opt_avx2 : %8.2f us (%.2f ns/call)\n", t_rattle_norm_opt, t_rattle_norm_opt * 1000.0 / (N * 32));
  std::printf("  rattle_fast_base      : %8.2f us (%.2f ns/call)\n", t_rattle_fast_base, t_rattle_fast_base * 1000.0 / (N * 32));
  std::printf("  rattle_fast_opt_avx2  : %8.2f us (%.2f ns/call)\n", t_rattle_fast_opt, t_rattle_fast_opt * 1000.0 / (N * 32));
  std::printf("  Geodesic_Inverse      : %8.2f us (%.1f ns/call)\n", t_geod_inv, t_geod_inv * 1000.0 / NG);
  std::printf("  Geodesic_Direct       : %8.2f us (%.1f ns/call)\n", t_geod_dir, t_geod_dir * 1000.0 / NG);
  std::printf("  GeodesicExact_Inverse : %8.2f us (%.1f ns/call)\n", t_geodex_inv, t_geodex_inv * 1000.0 / NG);
  (void)sink;
  return 0;
}
