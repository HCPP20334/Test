// Reproductions against the UNMODIFIED original header snapshot
// (original/pmalloc_win.hpp in this repo folder).
// Build: g++ -std=c++20 -O2 -pthread audit/orig_repro.cpp -o audit/orig_repro.exe
#include "../../../original/pmalloc_win.hpp"

#include <cstdio>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <cstdint>

struct ThrowCtor {
  int v;
  explicit ThrowCtor(int) { throw std::runtime_error("ctor"); }
};

struct ExcCopy {
  int v;
  static inline int countdown = -1;
  static inline int live = 0;
  explicit ExcCopy(int x) : v(x) { ++live; }
  ExcCopy(const ExcCopy &o) : v(o.v) {
    if (countdown == 0) throw std::runtime_error("copy");
    if (countdown > 0) --countdown;
    ++live;
  }
  ExcCopy(ExcCopy &&o) noexcept : v(o.v) { ++live; }
  ExcCopy &operator=(const ExcCopy &) = default;
  ExcCopy &operator=(ExcCopy &&) noexcept = default;
  ~ExcCopy() { --live; }
};

struct ExcMove {
  int v;
  static inline int countdown = -1;
  static inline int live = 0;
  explicit ExcMove(int x) : v(x) { ++live; }
  ExcMove(const ExcMove &) = delete;
  ExcMove(ExcMove &&o) : v(o.v) {
    if (countdown == 0) throw std::runtime_error("move");
    if (countdown > 0) --countdown;
    ++live;
  }
  ExcMove &operator=(ExcMove &&) = delete;
  ~ExcMove() { --live; }
};

struct ExcAssign {
  int v;
  static inline int countdown = -1;
  explicit ExcAssign(int x) : v(x) {}
  ExcAssign(const ExcAssign &o) : v(o.v) {}
  ExcAssign(ExcAssign &&o) noexcept : v(o.v) {}
  ExcAssign &operator=(const ExcAssign &o) { v = o.v; return *this; }
  ExcAssign &operator=(ExcAssign &&o) {
    if (countdown == 0) throw std::runtime_error("assign");
    if (countdown > 0) --countdown;
    v = o.v;
    return *this;
  }
};

int main(int argc, char **argv) {
  using namespace pmalloc;
  if (argc < 2) return 2;
  const char *m = argv[1];
  if (!std::strcmp(m, "align")) {
    void *p0 = pm_malloc_aligned(16, 0);
    void *p12 = pm_malloc_aligned(16, 12);
    void *p48 = pm_malloc_aligned(16, 48);
    std::printf("orig align: align=0 -> %s, align=12 -> %s, align=48(non-pow2) -> %s\n",
                p0 ? "NON-NULL (accepted)" : "null", p12 ? "NON-NULL (accepted)" : "null",
                p48 ? "NON-NULL" : "null");
    if (p0) pm_free(p0);
    if (p12) pm_free(p12);
    return 0;
  }
  if (!std::strcmp(m, "pm_new_throw")) {
    std::size_t base = pm_thread_stats().live_blocks;
    bool threw = false;
    try { (void)pm_new<ThrowCtor>(1); } catch (const std::runtime_error &) { threw = true; }
    std::size_t after = pm_thread_stats().live_blocks;
    std::printf("orig pm_new_throw: threw=%d live_blocks before=%zu after=%zu (leak=%zd)\n",
                (int)threw, base, after, (std::ptrdiff_t)after - (std::ptrdiff_t)base);
    return 0;
  }
  if (!std::strcmp(m, "copy_throw")) {
    ExcCopy::live = 0; ExcCopy::countdown = -1;
    std::size_t base = pm_thread_stats().live_blocks;
    vec<ExcCopy> a;
    for (int i = 0; i < 40; ++i) a.emplace_back(i);
    ExcCopy::countdown = 5;
    bool threw = false;
    try { vec<ExcCopy> b = a; (void)b; } catch (const std::runtime_error &) { threw = true; }
    ExcCopy::countdown = -1;
    std::size_t after = pm_thread_stats().live_blocks;
    std::printf("orig copy_throw: threw=%d live_objects=%d (expected 40) live_blocks delta=%zd (expected 0)\n",
                (int)threw, ExcCopy::live, (std::ptrdiff_t)after - (std::ptrdiff_t)base);
    return 0;
  }
  if (!std::strcmp(m, "initlist_throw")) {
    ExcCopy::live = 0; ExcCopy::countdown = 5;
    std::size_t base = pm_thread_stats().live_blocks;
    bool threw = false;
    try {
      vec<ExcCopy> c = {ExcCopy(0),  ExcCopy(1),  ExcCopy(2),  ExcCopy(3),  ExcCopy(4),
                        ExcCopy(5),  ExcCopy(6),  ExcCopy(7),  ExcCopy(8),  ExcCopy(9),
                        ExcCopy(10), ExcCopy(11), ExcCopy(12), ExcCopy(13), ExcCopy(14),
                        ExcCopy(15), ExcCopy(16), ExcCopy(17), ExcCopy(18), ExcCopy(19),
                        ExcCopy(20), ExcCopy(21), ExcCopy(22), ExcCopy(23), ExcCopy(24),
                        ExcCopy(25), ExcCopy(26), ExcCopy(27), ExcCopy(28), ExcCopy(29),
                        ExcCopy(30), ExcCopy(31), ExcCopy(32), ExcCopy(33), ExcCopy(34),
                        ExcCopy(35), ExcCopy(36), ExcCopy(37), ExcCopy(38), ExcCopy(39)};
      (void)c;
    } catch (const std::runtime_error &) { threw = true; }
    ExcCopy::countdown = -1;
    std::size_t after = pm_thread_stats().live_blocks;
    std::printf("orig initlist_throw: threw=%d live_objects=%d (expected 0) live_blocks delta=%zd (expected 0)\n",
                (int)threw, ExcCopy::live, (std::ptrdiff_t)after - (std::ptrdiff_t)base);
    return 0;
  }
  if (!std::strcmp(m, "reserve_throw")) {
    ExcMove::live = 0; ExcMove::countdown = -1;
    ptype::vec_t<ExcMove, 4> v;
    for (int i = 0; i < 4; ++i) v.emplace_back(i);
    ExcMove::countdown = 2;
    std::printf("orig reserve_throw: calling reserve(100) with throwing move...\n");
    std::fflush(stdout);
    v.reserve(100);
    std::printf("orig reserve_throw: survived?!\n");
    return 0;
  }
  if (!std::strcmp(m, "move_ctor_throw")) {
    ExcMove::live = 0; ExcMove::countdown = -1;
    ptype::vec_t<ExcMove, 4> a;
    for (int i = 0; i < 4; ++i) a.emplace_back(i);
    ExcMove::countdown = 1;
    std::printf("orig move_ctor_throw: moving inline vec with throwing move...\n");
    std::fflush(stdout);
    ptype::vec_t<ExcMove, 4> b = std::move(a);
    (void)b;
    std::printf("orig move_ctor_throw: survived?!\n");
    return 0;
  }
  if (!std::strcmp(m, "erase_throw")) {
    ExcAssign::countdown = -1;
    vec<ExcAssign> v;
    v.emplace_back(0); v.emplace_back(1); v.emplace_back(2);
    ExcAssign::countdown = 1;
    std::printf("orig erase_throw: erase(0,1) with throwing move-assign...\n");
    std::fflush(stdout);
    v.erase(0, 1);
    std::printf("orig erase_throw: survived?!\n");
    return 0;
  }
  return 2;
}
