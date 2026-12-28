#include "../pmalloc_win.hpp"
using namespace pmalloc::literals;
constexpr auto x = 18446744073709551616_u64; // 2^64
static_assert(x.get() == 0);
int main() { return 0; }
