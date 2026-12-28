// Compiled with -DPM_CHECKED_FALLBACK: forces the portable (MSVC) checked_*
// implementation in pmalloc_win.hpp and compares it with compiler builtins.
#include "../pmalloc_win.hpp"
#include <cstdint>
#include <cstdio>
#include <limits>
#include <type_traits>

constexpr bool mul_over_i8(int a, int b) {
  int8_t r = 0;
  return pmalloc::ptype::t::detail::checked_mul<int8_t>(
      static_cast<int8_t>(a), static_cast<int8_t>(b), r);
}

// Regressions for the signed negative * negative branch (was `a < mx / a`).
static_assert(mul_over_i8(-10, -13));
static_assert(mul_over_i8(-5, -30));
static_assert(mul_over_i8(-128, -1));
static_assert(mul_over_i8(-100, -2));
static_assert(mul_over_i8(-3, 43));
static_assert(!mul_over_i8(-2, 63));
static_assert(!mul_over_i8(-2, 64));
static_assert(!mul_over_i8(-128, 0));
static_assert(!mul_over_i8(-128, 1));

static int g_bad = 0;

template <class T> static void compare_one(T a, T b) {
  using namespace pmalloc::ptype::t::detail;
  T er{}, fr{};
  bool eb = __builtin_add_overflow(a, b, &er);
  bool fb = checked_add(a, b, fr);
  if (eb != fb || (!eb && er != fr)) {
    if (g_bad < 8)
      std::printf("FAIL add %s a=%lld b=%lld builtin=%d/%lld fallback=%d/%lld\n",
                  typeid(T).name(), (long long)a, (long long)b, eb, (long long)er, fb, (long long)fr);
    ++g_bad;
  }
  eb = __builtin_sub_overflow(a, b, &er);
  fb = checked_sub(a, b, fr);
  if (eb != fb || (!eb && er != fr)) {
    if (g_bad < 8)
      std::printf("FAIL sub %s a=%lld b=%lld builtin=%d/%lld fallback=%d/%lld\n",
                  typeid(T).name(), (long long)a, (long long)b, eb, (long long)er, fb, (long long)fr);
    ++g_bad;
  }
  eb = __builtin_mul_overflow(a, b, &er);
  fb = checked_mul(a, b, fr);
  if (eb != fb || (!eb && er != fr)) {
    if (g_bad < 8)
      std::printf("FAIL mul %s a=%lld b=%lld builtin=%d/%lld fallback=%d/%lld\n",
                  typeid(T).name(), (long long)a, (long long)b, eb, (long long)er, fb, (long long)fr);
    ++g_bad;
  }
}

template <class T> static void exhaustive_8() {
  const int lo = static_cast<int>(std::numeric_limits<T>::min());
  const int hi = static_cast<int>(std::numeric_limits<T>::max());
  for (int a = lo; a <= hi; ++a)
    for (int b = lo; b <= hi; ++b)
      compare_one<T>(static_cast<T>(a), static_cast<T>(b));
}

static uint64_t g_rng = 0x9E3779B97F4A7C15ull;
static uint64_t rnd() {
  g_rng ^= g_rng << 13; g_rng ^= g_rng >> 7; g_rng ^= g_rng << 17;
  return g_rng;
}

template <class T> static void sampled() {
  const T vals[] = {
      std::numeric_limits<T>::min(), std::numeric_limits<T>::max(),
      static_cast<T>(std::numeric_limits<T>::min() + 1),
      static_cast<T>(std::numeric_limits<T>::max() - 1),
      static_cast<T>(0), static_cast<T>(1), static_cast<T>(2),
      static_cast<T>(3), static_cast<T>(5), static_cast<T>(7),
      static_cast<T>(10), static_cast<T>(13), static_cast<T>(63),
      static_cast<T>(64), static_cast<T>(100), static_cast<T>(127),
      static_cast<T>(128), static_cast<T>(255), static_cast<T>(256),
      static_cast<T>(-1), static_cast<T>(-2), static_cast<T>(-5),
      static_cast<T>(-10), static_cast<T>(-13), static_cast<T>(-30),
      static_cast<T>(-100), static_cast<T>(-128)};
  constexpr size_t n = sizeof(vals) / sizeof(vals[0]);
  for (size_t i = 0; i < n; ++i)
    for (size_t j = 0; j < n; ++j) compare_one<T>(vals[i], vals[j]);
  for (int i = 0; i < 200000; ++i) {
    T a = static_cast<T>(rnd());
    T b = static_cast<T>(rnd());
    compare_one<T>(a, b);
  }
}

int main() {
  exhaustive_8<int8_t>();
  exhaustive_8<uint8_t>();
  sampled<int16_t>();
  sampled<uint16_t>();
  sampled<int32_t>();
  sampled<uint32_t>();
  sampled<int64_t>();
  sampled<uint64_t>();
  if (g_bad) { std::printf("fallback_checked: %d failures\n", g_bad); return 1; }
  std::printf("fallback_checked: OK\n");
  return 0;
}
