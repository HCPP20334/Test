#include "../pmalloc_win.hpp"

struct P { int x; };

// Global constructor runs before main() in this TU; it odr-uses pptr::ptr
// (and therefore the inline `ps`). Inline variable init must happen before
// first odr-use even with cross-TU static init order.
struct Probe {
  int ok = 0;
  Probe() {
    auto h1 = pmalloc::pptr::ptr<P>(P{1});
    auto h2 = pmalloc::pptr::ptr<P>(P{2});
    if (h1.p && h2.p && h1.idx != h2.idx && h1.valid() && h2.valid() &&
        h1->x == 1 && h2->x == 2)
      ok = 1;
    if (h1.p) pmalloc::pptr::del(h1, 1);
    if (h2.p) pmalloc::pptr::del(h2, 1);
  }
};

static Probe g_probe;
int g_static_init_ok() { return g_probe.ok; }
