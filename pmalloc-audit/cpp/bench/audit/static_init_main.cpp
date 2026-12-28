#include "../pmalloc_win.hpp"
#include <cstdio>

int g_static_init_ok();

int main() {
  int ok = g_static_init_ok();
  std::printf("static_init: ok=%d\n", ok);
  return ok ? 0 : 1;
}
