// Regression / audit tests for pmalloc_win.hpp (allocator + pptr + ptype).
// Build (g++ mingw): g++ -std=c++20 -O2 -pthread audit_test.cpp -o audit_test.exe
// Usage: audit_test <mode>
#include "../pmalloc_win.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      std::printf("  [FAIL] %s:%d: %s\n", __FILE__, __LINE__, #cond);          \
      std::fflush(stdout);                                                     \
      return 1;                                                                \
    }                                                                          \
  } while (0)

// ---------------------------------------------------------------------------
// 1. Allocator sweep: every small class + alignments + realloc/calloc.
// ---------------------------------------------------------------------------
static int mode_alloc_sweep() {
  using namespace pmalloc;
  int fails = 0;
  for (size_t size = 1; size <= 8192; ++size) {
    void *p = pm_malloc(size);
    if (!p) { std::printf("FAIL malloc(%zu) null\n", size); return 1; }
    size_t u = pm_usable_size(p);
    if (u < size) { std::printf("FAIL usable(%zu)=%zu\n", size, u); ++fails; }
    if ((reinterpret_cast<uintptr_t>(p) & (kAlign - 1)) != 0) {
      std::printf("FAIL align malloc(%zu) p=%p\n", size, p); ++fails;
    }
    std::memset(p, 0xA5, size);
    pm_free(p);
  }
  for (size_t al = 16; al <= 32768; al <<= 1) {
    for (size_t size : {size_t(1), size_t(16), size_t(17), size_t(100), size_t(1000),
                        size_t(4096), size_t(8192), size_t(8193), size_t(20000), size_t(70000)}) {
      void *p = pm_malloc_aligned(size, al);
      if (!p) { std::printf("FAIL malloc_aligned(%zu,%zu) null\n", size, al); ++fails; continue; }
      if ((reinterpret_cast<uintptr_t>(p) & (al - 1)) != 0) {
        std::printf("FAIL align(%zu) for size=%zu p=%p\n", al, size, p); ++fails;
      }
      size_t u = pm_usable_size(p);
      if (u < size) {
        std::printf("FAIL usable_aligned(%zu,%zu)=%zu\n", size, al, u); ++fails;
      }
      for (size_t i = 0; i < size; i += 61) static_cast<unsigned char *>(p)[i] = 0x5A;
      pm_free_aligned(p);
    }
  }
  for (size_t al : {size_t(16), size_t(64), size_t(256), size_t(1024), size_t(32768)}) {
    for (size_t sz0 : {size_t(1), size_t(30), size_t(1000), size_t(8000), size_t(9000), size_t(20000)}) {
      for (size_t sz1 : {size_t(1), size_t(17), size_t(2000), size_t(8192), size_t(15000), size_t(50000)}) {
        void *p = pm_malloc_aligned(sz0, al);
        if (!p) continue;
        std::memset(p, 0x3C, sz0);
        void *q = pm_realloc(p, sz1);
        if (!q) { std::printf("FAIL realloc(%zu->%zu, al=%zu) null\n", sz0, sz1, al); ++fails; break; }
        size_t u = pm_usable_size(q);
        if (u < sz1) {
          std::printf("FAIL realloc usable: al=%zu sz0=%zu sz1=%zu usable=%zu\n", al, sz0, sz1, u);
          ++fails;
        }
        size_t keep = sz0 < sz1 ? sz0 : sz1;
        if (keep && std::memcmp(q, std::string(keep, static_cast<char>(0x3C)).data(), keep) != 0) {
          std::printf("FAIL realloc content al=%zu %zu->%zu\n", al, sz0, sz1); ++fails;
        }
        std::memset(q, 0x77, sz1);
        pm_free(q);
      }
    }
  }
  for (size_t n : {size_t(1), size_t(16), size_t(1000), size_t(20000), size_t(100000)}) {
    unsigned char *p = static_cast<unsigned char *>(pm_calloc(1, n));
    if (!p) { std::printf("FAIL calloc(%zu) null\n", n); ++fails; continue; }
    for (size_t i = 0; i < n; ++i) if (p[i] != 0) { std::printf("FAIL calloc not zero n=%zu i=%zu\n", n, i); ++fails; break; }
    std::memset(p, 0xFF, n);
    pm_free(p);
    unsigned char *q = static_cast<unsigned char *>(pm_calloc(1, n));
    if (!q) { std::printf("FAIL calloc2(%zu) null\n", n); ++fails; continue; }
    for (size_t i = 0; i < n; ++i) if (q[i] != 0) { std::printf("FAIL calloc2 not zero n=%zu i=%zu\n", n, i); ++fails; break; }
    pm_free(q);
  }
  if (fails) { std::printf("alloc_sweep: %d failures\n", fails); return 1; }
  std::printf("alloc_sweep: OK\n");
  return 0;
}

// ---------------------------------------------------------------------------
// 1b. Contract checks for pm_malloc_aligned + aligned-large realloc.
// ---------------------------------------------------------------------------
static int mode_aligned_contract() {
  using namespace pmalloc;
  // invalid alignments must be rejected (0, non power of two)
  CHECK(pm_malloc_aligned(16, 0) == nullptr);
  CHECK(pm_malloc_aligned(16, 3) == nullptr);
  CHECK(pm_malloc_aligned(16, 12) == nullptr);
  CHECK(pm_malloc_aligned(16, 48) == nullptr);
  CHECK(pm_malloc_aligned(100, 1000) == nullptr);
  // valid small alignment 1 still allocates 16-aligned block
  void *p = pm_malloc_aligned(16, 1);
  CHECK(p != nullptr && (reinterpret_cast<uintptr_t>(p) & (kAlign - 1)) == 0);
  pm_free(p);
  // alignment >= kSegmentSize is unsupported (returns nullptr, no crash)
  CHECK(pm_malloc_aligned(16, kSegmentSize) == nullptr);
  // aligned-large realloc: usable size must account for the alignment offset
  p = pm_malloc_aligned(10000, 1024);
  CHECK(p != nullptr && reinterpret_cast<uintptr_t>(p) % 1024 == 0);
  size_t u0 = pm_usable_size(p);
  CHECK(u0 >= 10000);
  std::memset(p, 0x3C, u0);
  void *q = pm_realloc(p, 16000);
  CHECK(q != nullptr);
  CHECK(pm_usable_size(q) >= 16000);
  CHECK(std::memcmp(q, std::string(10000, static_cast<char>(0x3C)).data(), 10000) == 0);
  std::memset(q, 0x77, 16000);
  pm_free(q);
  std::printf("aligned_contract: OK\n");
  return 0;
}

// ---------------------------------------------------------------------------
// 2. Over-aligned objects through safe APIs.
// ---------------------------------------------------------------------------
struct alignas(256) Over256 { unsigned char b = 7; };
struct alignas(1024) Over1024 { unsigned char b = 9; };
struct alignas(32768) Over32768 { unsigned char b = 11; };

template <class T> static int check_one_over(const char *name) {
  using namespace pmalloc;
  int fails = 0;
  {
    auto h = pptr::ptr<T>();
    if (h.p == nullptr) { std::printf("FAIL pptr::ptr<%s> returned empty\n", name); ++fails; }
    else {
      if (reinterpret_cast<uintptr_t>(h.p) % alignof(T) != 0) {
        std::printf("FAIL pptr::ptr<%s> misaligned: %p %% %zu = %zu\n", name, (void *)h.p,
                    alignof(T), reinterpret_cast<uintptr_t>(h.p) % alignof(T));
        ++fails;
      }
      if (!h.valid()) { std::printf("FAIL handle invalid %s\n", name); ++fails; }
      pptr::del(h, 1);
    }
  }
  {
    T *p = pm_new<T>();
    if (!p) { std::printf("FAIL pm_new<%s> null\n", name); ++fails; }
    else {
      if (reinterpret_cast<uintptr_t>(p) % alignof(T) != 0) {
        std::printf("FAIL pm_new<%s> misaligned: %p %% %zu = %zu\n", name, (void *)p,
                    alignof(T), reinterpret_cast<uintptr_t>(p) % alignof(T));
        ++fails;
      }
      pm_delete(p);
    }
  }
  {
    vec<T> v;
    for (int i = 0; i < 40; ++i) v.push(T{});
    if (reinterpret_cast<uintptr_t>(v.data()) % alignof(T) != 0) {
      std::printf("FAIL vec<%s> heap misaligned\n", name); ++fails;
    }
  }
  return fails;
}

static int mode_overaligned_api() {
  int fails = 0;
  fails += check_one_over<Over256>("Over256");
  fails += check_one_over<Over1024>("Over1024");
  fails += check_one_over<Over32768>("Over32768");
  if (fails) { std::printf("overaligned_api: %d failures\n", fails); return 1; }
  std::printf("overaligned_api: OK\n");
  return 0;
}

// ---------------------------------------------------------------------------
// 3. vec_t::reference() after pop_back() (crash mode: must abort with UAF).
// ---------------------------------------------------------------------------
static int mode_vec_ref_revive() {
  using namespace pmalloc;
  vec<int> v;
  v.push(1);
  auto r = v.reference(0);
  v.pop_back();
  v.push(42); // no reallocation
  std::printf("expect UAF abort...\n");
  std::fflush(stdout);
  int got = r.get();
  std::printf("FAIL vec_t stale reference survived pop_back()+push(): got %d\n", got);
  return 1;
}

// ---------------------------------------------------------------------------
// 4. Non-trivial vec_t sanity (dtor counts + reference invalidation).
// ---------------------------------------------------------------------------
static std::atomic<int> g_live{0};
struct Tracked {
  int v;
  explicit Tracked(int x = 0) : v(x) { ++g_live; }
  Tracked(const Tracked &o) : v(o.v) { ++g_live; }
  Tracked(Tracked &&o) noexcept : v(o.v) { o.v = -1; ++g_live; }
  Tracked &operator=(const Tracked &o) { v = o.v; return *this; }
  Tracked &operator=(Tracked &&o) noexcept { v = o.v; o.v = -1; return *this; }
  ~Tracked() { --g_live; }
};

static int mode_nontrivial_vec() {
  using namespace pmalloc;
  g_live = 0;
  {
    vec<Tracked> a;
    for (int i = 0; i < 40; ++i) a.emplace_back(i);
    CHECK(a.size() == 40 && a[39].v == 39);
    vec<Tracked> b = a;
    CHECK(b.size() == 40 && b[7].v == 7);
    vec<Tracked> c;
    c = std::move(b);
    CHECK(b.size() == 0 && c.size() == 40 && c[39].v == 39);
    c.pop_back();
    CHECK(c.size() == 39);
    c.erase(0, 2);
    CHECK(c.size() == 37 && c[0].v == 2 && c[36].v == 38);
    c.push_back(Tracked(123));
    CHECK(c.size() == 38 && c[37].v == 123);
    b.push_back(Tracked(5));
    CHECK(b.size() == 1 && b[0].v == 5);
    c.clear();
    CHECK(c.size() == 0);
  }
  if (g_live.load() != 0) { std::printf("FAIL live=%d\n", g_live.load()); return 1; }
  std::printf("nontrivial_vec: OK\n");
  return 0;
}

// ---------------------------------------------------------------------------
// 4b. Exception safety: pm_new / pptr::ptr / vec_t.
// ---------------------------------------------------------------------------
struct ThrowCtor {
  int v;
  explicit ThrowCtor(int) { throw std::runtime_error("ctor"); }
};
struct alignas(256) OverThrow {
  OverThrow() { throw std::runtime_error("over ctor"); }
};

static int mode_pm_new_throw() {
  using namespace pmalloc;
  std::size_t base = pm_thread_stats().live_blocks;
  bool threw = false;
  try { (void)pm_new<ThrowCtor>(1); } catch (const std::runtime_error &) { threw = true; }
  CHECK(threw);
  CHECK(pm_thread_stats().live_blocks == base);

  bool threw2 = false;
  try { auto h = pptr::ptr<ThrowCtor>(3); (void)h; } catch (const std::runtime_error &) { threw2 = true; }
  CHECK(threw2);
  CHECK(pm_thread_stats().live_blocks == base);

  // over-aligned allocation constructor throw: must not leak OS memory
  pm_large_release();
  auto before = pm_stats();
  bool threw3 = false;
  try { (void)pm_new<OverThrow>(); } catch (const std::runtime_error &) { threw3 = true; }
  CHECK(threw3);
  pm_large_release();
  auto after = pm_stats();
  CHECK(after.os_bytes == before.os_bytes);
  CHECK(after.large_cache_bytes == 0);

  std::printf("pm_new_throw: OK\n");
  return 0;
}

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
  static inline int live = 0;
  explicit ExcAssign(int x) : v(x) { ++live; }
  ExcAssign(const ExcAssign &o) : v(o.v) { ++live; }
  ExcAssign(ExcAssign &&o) noexcept : v(o.v) { ++live; }
  ExcAssign &operator=(const ExcAssign &o) { v = o.v; return *this; }
  ExcAssign &operator=(ExcAssign &&o) {
    if (countdown == 0) throw std::runtime_error("assign");
    if (countdown > 0) --countdown;
    v = o.v;
    return *this;
  }
  ~ExcAssign() { --live; }
};

static int mode_vec_exceptions() {
  using namespace pmalloc;
  const std::size_t base = pm_thread_stats().live_blocks;

  // 1) copy ctor throws midway: no leak of heap buffer / constructed copies
  {
    ExcCopy::live = 0; ExcCopy::countdown = -1;
    {
      vec<ExcCopy> a;
      for (int i = 0; i < 40; ++i) a.emplace_back(i);
      CHECK(a.size() == 40 && ExcCopy::live == 40);
      CHECK(pm_thread_stats().live_blocks == base + 1);
      ExcCopy::countdown = 5;
      bool threw = false;
      try { vec<ExcCopy> b = a; (void)b; } catch (const std::runtime_error &) { threw = true; }
      ExcCopy::countdown = -1;
      CHECK(threw);
      CHECK(ExcCopy::live == 40);
      CHECK(pm_thread_stats().live_blocks == base + 1);
      CHECK(a[39].v == 39);
    }
    CHECK(ExcCopy::live == 0);
    CHECK(pm_thread_stats().live_blocks == base);
  }

  // 2) initializer_list ctor throws midway: no leak
  {
    ExcCopy::live = 0; ExcCopy::countdown = -1;
    ExcCopy::countdown = 5;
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
    CHECK(threw);
    CHECK(ExcCopy::live == 0);
    CHECK(pm_thread_stats().live_blocks == base);
  }

  // 3) reserve() with throwing move ctor: exception propagates, no leak
  {
    ExcMove::live = 0; ExcMove::countdown = -1;
    {
      ptype::vec_t<ExcMove, 4> v;
      for (int i = 0; i < 4; ++i) v.emplace_back(i);
      CHECK(v.size() == 4 && v.capacity() == 4);
      ExcMove::countdown = 2;
      bool threw = false;
      try { v.reserve(100); } catch (const std::runtime_error &) { threw = true; }
      ExcMove::countdown = -1;
      CHECK(threw);
      CHECK(v.size() == 4 && v.capacity() == 4);
      CHECK(ExcMove::live == 4);
      CHECK(pm_thread_stats().live_blocks == base);
      v.emplace_back(4); // still usable, grows
      CHECK(v.size() == 5 && v[4].v == 4);
    }
    CHECK(ExcMove::live == 0);
    CHECK(pm_thread_stats().live_blocks == base);
  }

  // 4) move-construct from inline (SBO) vec with throwing move: no terminate/leak
  {
    ExcMove::live = 0; ExcMove::countdown = -1;
    {
      ptype::vec_t<ExcMove, 4> a;
      for (int i = 0; i < 4; ++i) a.emplace_back(i);
      ExcMove::countdown = 1; // first move ok, second throws
      bool threw = false;
      try { ptype::vec_t<ExcMove, 4> b = std::move(a); (void)b; } catch (const std::runtime_error &) { threw = true; }
      ExcMove::countdown = -1;
      CHECK(threw);
      CHECK(a.size() == 4);
      CHECK(ExcMove::live == 4);
      CHECK(pm_thread_stats().live_blocks == base);
    }
    CHECK(ExcMove::live == 0);
    CHECK(pm_thread_stats().live_blocks == base);
  }

  // 5) throwing move-assignment inside erase() propagates instead of terminate
  {
    ExcAssign::live = 0; ExcAssign::countdown = -1;
    {
      vec<ExcAssign> v;
      v.emplace_back(0); v.emplace_back(1); v.emplace_back(2);
      ExcAssign::countdown = 1; // first assignment ok, second throws
      bool threw = false;
      try { v.erase(0, 1); } catch (const std::runtime_error &) { threw = true; }
      ExcAssign::countdown = -1;
      CHECK(threw);
      CHECK(v.size() == 3);
      CHECK(ExcAssign::live == 3);
    }
    CHECK(ExcAssign::live == 0);
  }

  std::printf("vec_exceptions: OK\n");
  return 0;
}

// ---------------------------------------------------------------------------
// 4c. Literal values (compile-time) - overflow rejection checked in run_audit.ps1.
// ---------------------------------------------------------------------------
static int mode_literals_ok() {
  using namespace pmalloc::literals;
  constexpr auto umax = (18446744073709551615_u64).get();
  static_assert(umax == 18446744073709551615ull);
  static_assert((0_u64).get() == 0);
  static_assert((0_i32).get() == 0);
  static_assert((127_i8).get() == 127);
  static_assert((255_u8).get() == 255);
  static_assert((32767_i16).get() == 32767);
  static_assert((65535_u16).get() == 65535);
  static_assert((2147483647_i32).get() == 2147483647);
  static_assert((4294967295_u32).get() == 4294967295u);
  static_assert((9223372036854775807_i64).get() == 9223372036854775807ll);
  static_assert((1.0_d).get() == 1.0);
  static_assert((1.5_f32).get() == 1.5f);
  std::printf("literals_ok: OK\n");
  return 0;
}

// ---------------------------------------------------------------------------
// 5. Raw allocator multithread stress: owner thread exits while blocks are
//    freed remotely; adoption; aligned/large allocations; collect.
// ---------------------------------------------------------------------------
struct SharedBlocks {
  std::mutex mu;
  struct Blk { void *p; size_t sz; unsigned char pat; };
  std::vector<Blk> blocks;
  std::atomic<int> ready{0};
};

static int mode_stress_raw_threads() {
  using namespace pmalloc;
  const int kRounds = 12;
  for (int round = 0; round < kRounds; ++round) {
    auto sb = std::make_shared<SharedBlocks>();
    auto worker = [sb, round] {
      const int n = 400;
      std::vector<SharedBlocks::Blk> local;
      local.reserve(n);
      for (int i = 0; i < n; ++i) {
        size_t kind = (i + round) % 5;
        size_t sz = kind == 0 ? 1 + (i * 37) % 8192 : kind == 1 ? 16 + (i % 16) * 16
                  : kind == 2 ? 9000 + (i * 131) % 50000 : kind == 3 ? 20000 + (i % 7) * 1000
                  : 100 + (i % 300);
        size_t al = kind == 4 ? (size_t(256) << (i % 4)) : 16;
        void *p = al > 16 ? pm_malloc_aligned(sz, al) : pm_malloc(sz);
        if (!p) continue;
        unsigned char pat = static_cast<unsigned char>(1 + (i % 200));
        std::memset(p, pat, sz);
        local.push_back({p, sz, pat});
      }
      {
        std::lock_guard<std::mutex> lk(sb->mu);
        sb->blocks = local;
      }
      sb->ready.store(1);
    };
    std::thread t(worker);
    while (!sb->ready.load()) std::this_thread::yield();
    std::vector<SharedBlocks::Blk> mine;
    {
      std::lock_guard<std::mutex> lk(sb->mu);
      mine = sb->blocks;
    }
    for (auto &b : mine) {
      unsigned char *p = static_cast<unsigned char *>(b.p);
      for (size_t i = 0; i < b.sz; i += 97) {
        if (p[i] != b.pat) { std::printf("FAIL stress_raw: corrupted round=%d i=%zu\n", round, i); t.join(); return 1; }
      }
    }
    size_t half = mine.size() / 2;
    for (size_t i = 0; i < half; ++i) pm_free(mine[i].p);
    t.join();
    for (size_t i = half; i < mine.size(); ++i) pm_free(mine[i].p);
    std::vector<std::pair<void *, unsigned char>> churn;
    for (int i = 0; i < 500; ++i) {
      size_t sz = 1 + (i * 53) % 2000;
      void *p = pm_malloc(sz);
      if (!p) { std::printf("FAIL stress_raw: malloc null\n"); return 1; }
      unsigned char pat = static_cast<unsigned char>(i * 7 + round);
      std::memset(p, pat, sz);
      churn.push_back({p, pat});
    }
    for (auto &c : churn) {
      unsigned char *p = static_cast<unsigned char *>(c.first);
      if (p[0] != c.second) { std::printf("FAIL stress_raw: churn alias\n"); return 1; }
      pm_free(c.first);
    }
    pm_collect();
  }
  std::printf("stress_raw_threads: OK\n");
  return 0;
}

// ---------------------------------------------------------------------------
// 6. pptr cross-thread stress: pin_guard reads, del from other thread,
//    creator thread exits, slot reuse.
// ---------------------------------------------------------------------------
struct PObj {
  uint64_t magic;
  uint64_t payload;
  static constexpr uint64_t kAlive = 0xC0FFEE1234567890ull;
  PObj(uint64_t p) : magic(kAlive), payload(p) {}
  ~PObj() { magic = 0xDEAD; }
};
struct SharedHandles {
  std::mutex mu;
  std::vector<pmalloc::pptr::handle<PObj>> hs;
  std::atomic<int> ready{0};
};

static int mode_stress_pptr_threads() {
  using namespace pmalloc;
  for (int round = 0; round < 10; ++round) {
    auto sh = std::make_shared<SharedHandles>();
    std::thread creator([sh, round] {
      std::vector<pptr::handle<PObj>> local;
      for (int i = 0; i < 150; ++i) {
        auto h = pptr::ptr<PObj>(uint64_t(round) * 1000 + i);
        if (h.p) local.push_back(h);
      }
      std::lock_guard<std::mutex> lk(sh->mu);
      sh->hs = local;
      sh->ready.store(1);
    });
    while (!sh->ready.load()) std::this_thread::yield();
    std::vector<pptr::handle<PObj>> hs;
    { std::lock_guard<std::mutex> lk(sh->mu); hs = sh->hs; }
    creator.join();
    std::vector<std::thread> readers;
    std::atomic<int> bad{0};
    for (size_t t = 0; t < 3; ++t) {
      readers.emplace_back([&hs, &bad, t] {
        for (size_t i = t; i < hs.size(); i += 3) {
          pptr::pin_guard<PObj> g(hs[i]);
          if (!g) { ++bad; continue; }
          if (g->magic != PObj::kAlive) ++bad;
          if (g->payload != 0 && g->payload % 1000 >= 150) ++bad;
          (void)g->payload;
        }
      });
    }
    for (auto &th : readers) th.join();
    if (bad.load()) { std::printf("FAIL pptr stress readers bad=%d\n", bad.load()); return 1; }
    std::atomic<size_t> idx{0};
    auto deleter = [&] {
      for (;;) {
        size_t i = idx.fetch_add(1);
        if (i >= hs.size()) break;
        bool ok = pptr::del(hs[i], 1);
        if (!ok) { std::printf("FAIL pptr del returned false i=%zu\n", i); std::abort(); }
        if (pptr::del(hs[i], 1)) { std::printf("FAIL pptr double del true\n"); std::abort(); }
      }
    };
    std::thread d1(deleter), d2(deleter);
    deleter();
    d1.join(); d2.join();
    pptr::flush_garbage();
  }
  std::printf("stress_pptr_threads: OK\n");
  return 0;
}

static int mode_stress_pptr_churn() {
  using namespace pmalloc;
  std::atomic<int> bad{0};
  auto run = [&bad](int tid) {
    for (int i = 0; i < 20000; ++i) {
      auto h = pptr::ptr<PObj>(uint64_t(tid) * 100000 + i);
      if (!h.p) { ++bad; continue; }
      {
        pptr::pin_guard<PObj> g(h);
        if (!g || g->magic != PObj::kAlive || g->payload != uint64_t(tid) * 100000 + i) ++bad;
      }
      if (!pptr::del(h, 1)) ++bad;
      if (h.p != nullptr) ++bad;
      if (h.valid()) ++bad;
    }
  };
  std::vector<std::thread> ts;
  for (int t = 0; t < 6; ++t) ts.emplace_back(run, t);
  for (auto &t : ts) t.join();
  if (bad.load()) { std::printf("FAIL pptr churn bad=%d\n", bad.load()); return 1; }
  std::printf("stress_pptr_churn: OK\n");
  return 0;
}

// ---------------------------------------------------------------------------
// 7. pptr handle::get()/operator-> vs concurrent del (TOCTOU diagnostics).
//    Deterministic: raw pointer from get() is read after del in another thread.
//    Probabilistic: handle-> member read racing with del.
// ---------------------------------------------------------------------------
static int mode_pptr_handle_race() {
  using namespace pmalloc;
  // deterministic: get() returns a raw pointer, another thread deletes object
  {
    auto h = pptr::ptr<PObj>(77);
    PObj *p = h.get();
    CHECK(p != nullptr && p->magic == PObj::kAlive);
    std::thread delthread([h]() mutable {
      pptr::del(h, 1);
      pptr::flush_garbage();
    });
    delthread.join();
    uint64_t magic = p->magic; // object lifetime ended; memory still mapped
    std::printf("pptr handle race: get() pointer after remote del reads magic=0x%llX (alive=0x%llX)\n",
                (unsigned long long)magic, (unsigned long long)PObj::kAlive);
    pptr::flush_garbage();
  }
  // Note: handle::operator-> has the same TOCTOU window between its internal
  // valid() check and the member read; do not dereference handles concurrently
  // with del() from another thread - use pin_guard for that.
  std::printf("pptr handle race: get() returned dangling raw T* (documented: not tracked; use pin_guard)\n");
  return 0;
}

int main(int argc, char **argv) {
  if (argc < 2) {
    std::printf("usage: %s <mode>\n", argv[0]);
    return 1;
  }
  const char *m = argv[1];
  if (!std::strcmp(m, "alloc_sweep")) return mode_alloc_sweep();
  if (!std::strcmp(m, "aligned_contract")) return mode_aligned_contract();
  if (!std::strcmp(m, "overaligned_api")) return mode_overaligned_api();
  if (!std::strcmp(m, "vec_ref_revive")) return mode_vec_ref_revive();
  if (!std::strcmp(m, "nontrivial_vec")) return mode_nontrivial_vec();
  if (!std::strcmp(m, "pm_new_throw")) return mode_pm_new_throw();
  if (!std::strcmp(m, "vec_exceptions")) return mode_vec_exceptions();
  if (!std::strcmp(m, "literals_ok")) return mode_literals_ok();
  if (!std::strcmp(m, "stress_raw_threads")) return mode_stress_raw_threads();
  if (!std::strcmp(m, "stress_pptr_threads")) return mode_stress_pptr_threads();
  if (!std::strcmp(m, "stress_pptr_churn")) return mode_stress_pptr_churn();
  if (!std::strcmp(m, "pptr_handle_race")) return mode_pptr_handle_race();
  std::printf("unknown mode: %s\n", m);
  return 1;
}
