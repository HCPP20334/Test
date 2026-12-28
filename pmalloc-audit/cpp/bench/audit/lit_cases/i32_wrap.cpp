#include "../pmalloc_win.hpp"
using namespace pmalloc::literals;
constexpr auto x = 18446744073709551621_i32; // 2^64 + 5
static_assert(x.get() == 5);
int main() { return 0; }
