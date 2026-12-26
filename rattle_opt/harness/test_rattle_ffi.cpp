#include <GeographicLib/Math.hpp>
#include "geographiclib_rattle.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <vector>

using GeographicLib::Math;

static uint64_t f64_bits(double v) {
  uint64_t b = 0;
  std::memcpy(&b, &v, sizeof(b));
  return b;
}

static uint32_t f32_bits(float v) {
  uint32_t b = 0;
  std::memcpy(&b, &v, sizeof(b));
  return b;
}

static uint64_t ulp_diff_f64(double a, double b) {
  if (std::isnan(a) && std::isnan(b)) return 0;
  if (std::isnan(a) || std::isnan(b)) return UINT64_MAX;
  if (a == b) return 0;
  if (std::isinf(a) || std::isinf(b)) return UINT64_MAX;
  uint64_t ua = f64_bits(a), ub = f64_bits(b);
  int64_t ia = (ua & (1ULL << 63)) ? -static_cast<int64_t>(ua & ~(1ULL << 63))
                                   : static_cast<int64_t>(ua);
  int64_t ib = (ub & (1ULL << 63)) ? -static_cast<int64_t>(ub & ~(1ULL << 63))
                                   : static_cast<int64_t>(ub);
  int64_t d = ia >= ib ? (ia - ib) : (ib - ia);
  return static_cast<uint64_t>(d);
}

static uint32_t ulp_diff_f32(float a, float b) {
  if (std::isnan(a) && std::isnan(b)) return 0;
  if (std::isnan(a) || std::isnan(b)) return UINT32_MAX;
  if (a == b) return 0;
  if (std::isinf(a) || std::isinf(b)) return UINT32_MAX;
  uint32_t ua = f32_bits(a), ub = f32_bits(b);
  int32_t ia = (ua & (1U << 31)) ? -static_cast<int32_t>(ua & ~(1U << 31))
                                 : static_cast<int32_t>(ua);
  int32_t ib = (ub & (1U << 31)) ? -static_cast<int32_t>(ub & ~(1U << 31))
                                 : static_cast<int32_t>(ub);
  int32_t d = ia >= ib ? (ia - ib) : (ib - ia);
  return static_cast<uint32_t>(d);
}

static bool same_f64(double a, double b) {
  if (std::isnan(a) && std::isnan(b)) return true;
  return f64_bits(a) == f64_bits(b);
}

// Independent high-precision reference using long double (80-bit extended on x86-64).
// When the exact norm overflows binary64 (e.g., (DBL_MAX, DBL_MAX)), IEEE-754
// hypot(double, double) overflows to +Inf, yielding signed zero after division.
static void ref_norm_f64(double x, double y, double &rx, double &ry) {
  long double lx = static_cast<long double>(x);
  long double ly = static_cast<long double>(y);
  long double h = std::hypot(lx, ly);
  if (std::isinf(static_cast<double>(h))) {
    double dh = std::numeric_limits<double>::infinity();
    rx = x / dh;
    ry = y / dh;
    return;
  }
  rx = static_cast<double>(lx / h);
  ry = static_cast<double>(ly / h);
}

// Reference using exact double-precision for float inputs
static void ref_norm_f32(float x, float y, float &rx, float &ry) {
  double dx = static_cast<double>(x);
  double dy = static_cast<double>(y);
  double h = std::hypot(dx, dy);
  if (std::isinf(static_cast<float>(h))) {
    float fh = std::numeric_limits<float>::infinity();
    rx = x / fh;
    ry = y / fh;
    return;
  }
  rx = static_cast<float>(dx / h);
  ry = static_cast<float>(dy / h);
}

static void prev_norm_f64(double x, double y, double &px, double &py) {
  double h = std::hypot(x, y);
  px = x / h;
  py = y / h;
}

static void prev_norm_f32(float x, float y, float &px, float &py) {
  float h = std::hypot(x, y);
  px = x / h;
  py = y / h;
}

int main() {
  std::vector<double> xs, ys;
  auto push = [&](double x, double y) {
    xs.push_back(x);
    ys.push_back(y);
  };

  const double inf = std::numeric_limits<double>::infinity();
  const double qnan = std::numeric_limits<double>::quiet_NaN();
  const double dmax = std::numeric_limits<double>::max();
  const double dmin = std::numeric_limits<double>::min();
  const double dden = std::numeric_limits<double>::denorm_min();

  // Special values & signed zeros
  double specials[] = {0.0, -0.0, 1.0, -1.0, inf, -inf, qnan};
  for (double a : specials)
    for (double b : specials)
      push(a, b);

  // Boundary values around 2^-480 and 2^500
  const double lo = std::ldexp(1.0, -480);
  const double hi = std::ldexp(1.0, 500);
  double bounds[] = {
    dden, dden * 7.0, std::ldexp(1.0, -1050), dmin,
    std::ldexp(1.0, -520), std::ldexp(1.0, -512), std::ldexp(1.0, -511),
    std::ldexp(1.0, -507), std::nextafter(lo, 0.0), lo, std::nextafter(lo, 1.0),
    1e-100, 1e-16, 0.6102683302836215, 0.7906090004346522,
    0.7906090004346522 + 1e-16, 3.0, 4.0, 1e100,
    std::nextafter(hi, 0.0), hi, std::nextafter(hi, inf),
    std::ldexp(1.0, 512), 1e200, 1e308, dmax
  };
  for (double a : bounds) {
    for (double b : bounds) {
      push(a, b);
      push(-a, b);
    }
  }

  // Deterministic pseudo-random normal geodesic-range pairs (10,000)
  uint64_t rng = 0x9e3779b97f4a7c15ULL;
  auto next_u64 = [&]() -> uint64_t {
    rng ^= rng >> 12;
    rng ^= rng << 25;
    rng ^= rng >> 27;
    return rng * 0x2545F4914F6CDD1DULL;
  };
  auto next_unit = [&]() -> double {
    return static_cast<double>(static_cast<int64_t>(next_u64() >> 11)) *
           (1.0 / 9007199254740992.0);
  };
  for (int i = 0; i < 10000; ++i) {
    double a = next_unit() * 2.0 - 1.0;
    double b = next_unit() * 2.0 - 1.0;
    push(a, b);
  }
  // Wide exponent random pairs (2,000)
  for (int i = 0; i < 2000; ++i) {
    int ea = static_cast<int>(next_u64() % 2000) - 1000;
    int eb = ea + static_cast<int>(next_u64() % 61) - 30;
    double a = std::ldexp(next_unit() * 2.0 - 1.0, ea);
    double b = std::ldexp(next_unit() * 2.0 - 1.0, eb);
    push(a, b);
  }

  const size_t n = xs.size();
  std::vector<double> hb(n), ho(n), bx(n), by(n), ox(n), oy(n), fbx(n), fby(n), fox(n), foy(n);

  geographiclib_rattle_hypot_batch_base(xs.data(), n, ys.data(), n, hb.data(), n);
  geographiclib_rattle_hypot_batch_opt(xs.data(), n, ys.data(), n, ho.data(), n);
  geographiclib_rattle_norm2_batch_base(xs.data(), n, ys.data(), n, bx.data(), n, by.data(), n);
  geographiclib_rattle_norm2_batch_opt(xs.data(), n, ys.data(), n, ox.data(), n, oy.data(), n);
  geographiclib_rattle_norm2_fast_batch_base(xs.data(), n, ys.data(), n, fbx.data(), n, fby.data(), n);
  geographiclib_rattle_norm2_fast_batch_opt(xs.data(), n, ys.data(), n, fox.data(), n, foy.data(), n);

  size_t rattle_mismatches = 0;
  for (size_t i = 0; i < n; ++i) {
    if (!same_f64(hb[i], ho[i]) ||
        !same_f64(bx[i], ox[i]) || !same_f64(by[i], oy[i]) ||
        !same_f64(fbx[i], fox[i]) || !same_f64(fby[i], foy[i])) {
      ++rattle_mismatches;
      if (rattle_mismatches <= 5) {
        std::printf("RATTLE MISMATCH at i=%zu x=%.17g y=%.17g\n", i, xs[i], ys[i]);
      }
    }
  }

  // Compare live GeographicLib::Math::norm<double> vs previous std::hypot & independent long double ref
  size_t diff_vs_prev = 0, closer_to_ref = 0, farther_from_ref = 0, tie_ref = 0;
  uint64_t max_ulp_vs_prev = 0, max_ulp_vs_ref = 0, max_ulp_prev_vs_ref = 0;
  size_t worst_i = 0;
  size_t live_vs_rattle_fast_diffs = 0;
  uint64_t fnv = 14695981039346656037ULL;

  for (size_t i = 0; i < n; ++i) {
    double cx = xs[i], cy = ys[i];
    Math::norm(cx, cy);
    uint64_t bcx = std::isnan(cx) ? 0x7ff8000000000000ULL : f64_bits(cx);
    uint64_t bcy = std::isnan(cy) ? 0x7ff8000000000000ULL : f64_bits(cy);
    fnv = (fnv ^ bcx) * 1099511628211ULL;
    fnv = (fnv ^ bcy) * 1099511628211ULL;

    double px = 0, py = 0, rx = 0, ry = 0;
    prev_norm_f64(xs[i], ys[i], px, py);
    ref_norm_f64(xs[i], ys[i], rx, ry);

    // Check signed zero / Inf / NaN exact match with std::hypot
    if (std::isnan(cx) != std::isnan(px) || std::isnan(cy) != std::isnan(py) ||
        std::isinf(cx) != std::isinf(px) || std::isinf(cy) != std::isinf(py)) {
      std::printf("SPECIAL MISMATCH at i=%zu x=%.17g y=%.17g live=(%.17g,%.17g) prev=(%.17g,%.17g)\n",
                  i, xs[i], ys[i], cx, cy, px, py);
      return 1;
    }
    if ((cx == 0.0 && px == 0.0 && std::signbit(cx) != std::signbit(px)) ||
        (cy == 0.0 && py == 0.0 && std::signbit(cy) != std::signbit(py))) {
      std::printf("SIGNED ZERO MISMATCH at i=%zu x=%.17g y=%.17g\n", i, xs[i], ys[i]);
      return 1;
    }

    uint64_t ux_prev = ulp_diff_f64(cx, px);
    uint64_t uy_prev = ulp_diff_f64(cy, py);
    uint64_t u_prev = ux_prev > uy_prev ? ux_prev : uy_prev;
    if (u_prev > max_ulp_vs_prev) {
      max_ulp_vs_prev = u_prev;
      worst_i = i;
    }

    uint64_t ux_ref = ulp_diff_f64(cx, rx);
    uint64_t uy_ref = ulp_diff_f64(cy, ry);
    uint64_t u_ref = ux_ref > uy_ref ? ux_ref : uy_ref;

    uint64_t upx_ref = ulp_diff_f64(px, rx);
    uint64_t upy_ref = ulp_diff_f64(py, ry);
    uint64_t up_ref = upx_ref > upy_ref ? upx_ref : upy_ref;

    // Check normal-range vs fallback-range invariants separately
    double ax = std::fabs(xs[i]), ay = std::fabs(ys[i]);
    if (ax <= hi && ay <= hi && (ax >= lo || ay >= lo)) {
      if (u_ref > max_ulp_vs_ref) max_ulp_vs_ref = u_ref;
      if (up_ref > max_ulp_prev_vs_ref) max_ulp_prev_vs_ref = up_ref;
      if (!same_f64(cx, fox[i]) || !same_f64(cy, foy[i])) {
        ++live_vs_rattle_fast_diffs;
      }
    } else {
      // Outside normal range: MUST be 0-ULP bit-identical to std::hypot fallback!
      if (!same_f64(cx, px) || !same_f64(cy, py)) {
        std::printf("FALLBACK MISMATCH at i=%zu x=%.17g y=%.17g\n", i, xs[i], ys[i]);
        return 1;
      }
    }

    if (!same_f64(cx, px) || !same_f64(cy, py)) {
      ++diff_vs_prev;
      long double lx = static_cast<long double>(xs[i]);
      long double ly = static_cast<long double>(ys[i]);
      long double lh = std::hypot(lx, ly);
      long double ec = std::fabsl(static_cast<long double>(cx) - lx / lh) +
                       std::fabsl(static_cast<long double>(cy) - ly / lh);
      long double ep = std::fabsl(static_cast<long double>(px) - lx / lh) +
                       std::fabsl(static_cast<long double>(py) - ly / lh);
      if (ec < ep) ++closer_to_ref;
      else if (ec > ep) ++farther_from_ref;
      else ++tie_ref;
    }
  }

  // Float (binary32) test
  size_t f32_n = 0, f32_diffs = 0;
  uint32_t f32_max_ulp_prev = 0, f32_max_ulp_ref = 0;
  const float flo = std::ldexp(1.0f, -48);
  const float fhi = std::ldexp(1.0f, 60);
  const float finf = std::numeric_limits<float>::infinity();
  const float fnan = std::numeric_limits<float>::quiet_NaN();
  float fbounds[] = {
    0.0f, -0.0f, std::numeric_limits<float>::denorm_min(),
    std::numeric_limits<float>::min(), std::ldexp(1.0f, -64),
    std::nextafter(flo, 0.0f), flo, std::nextafter(flo, 1.0f),
    0.6102683f, 0.7906090f, 3.0f, 4.0f,
    std::nextafter(fhi, 0.0f), fhi, std::nextafter(fhi, finf),
    1e30f, std::numeric_limits<float>::max(), finf, -finf, fnan
  };
  for (float a : fbounds) {
    for (float b : fbounds) {
      float cx = a, cy = b;
      Math::norm(cx, cy);
      float px = 0, py = 0, rx = 0, ry = 0;
      prev_norm_f32(a, b, px, py);
      ref_norm_f32(a, b, rx, ry);
      ++f32_n;
      if (std::isnan(cx) != std::isnan(px) || std::isnan(cy) != std::isnan(py) ||
          std::isinf(cx) != std::isinf(px) || std::isinf(cy) != std::isinf(py)) {
        std::printf("F32 SPECIAL MISMATCH a=%.9g b=%.9g\n", a, b);
        return 1;
      }
      uint32_t up = std::max(ulp_diff_f32(cx, px), ulp_diff_f32(cy, py));
      uint32_t ur = std::max(ulp_diff_f32(cx, rx), ulp_diff_f32(cy, ry));
      float fa = std::fabs(a), fb = std::fabs(b);
      if (fa <= fhi && fb <= fhi && (fa >= flo || fb >= flo)) {
        if (up > f32_max_ulp_prev) f32_max_ulp_prev = up;
        if (ur > f32_max_ulp_ref) f32_max_ulp_ref = ur;
      } else if (up != 0) {
        std::printf("F32 FALLBACK MISMATCH a=%.9g b=%.9g\n", a, b);
        return 1;
      }
      if (up > 0) ++f32_diffs;
    }
  }

  std::printf("N_f64=%zu rattle_base_vs_opt_mismatches=%zu\n", n, rattle_mismatches);
  std::printf("live_f64: fnv64=0x%016llx diff_vs_prev=%zu (closer=%zu farther=%zu tie=%zu) max_ulp_vs_prev=%llu max_ulp_vs_ref=%llu (prev_vs_ref=%llu)\n",
              static_cast<unsigned long long>(fnv), diff_vs_prev, closer_to_ref, farther_from_ref, tie_ref,
              static_cast<unsigned long long>(max_ulp_vs_prev),
              static_cast<unsigned long long>(max_ulp_vs_ref),
              static_cast<unsigned long long>(max_ulp_prev_vs_ref));
  std::printf("live_f64_normal_vs_rattle_fast_opt_diffs=%zu\n", live_vs_rattle_fast_diffs);
  if (diff_vs_prev > 0) {
    double cx = xs[worst_i], cy = ys[worst_i], px, py, rx, ry;
    Math::norm(cx, cy);
    prev_norm_f64(xs[worst_i], ys[worst_i], px, py);
    ref_norm_f64(xs[worst_i], ys[worst_i], rx, ry);
    std::printf("worst_case[%zu]: x=%.17g y=%.17g prev=(%.17g,%.17g) live=(%.17g,%.17g) ref=(%.17g,%.17g)\n",
                worst_i, xs[worst_i], ys[worst_i], px, py, cx, cy, rx, ry);
  }
  std::printf("live_f32: N=%zu diff_vs_prev=%zu max_ulp_vs_prev=%u max_ulp_vs_ref=%u\n",
              f32_n, f32_diffs, f32_max_ulp_prev, f32_max_ulp_ref);

  if (rattle_mismatches != 0 || max_ulp_vs_ref > 2 || f32_max_ulp_ref > 2) {
    return 1;
  }
  return 0;
}
