#include "../pmalloc_win.hpp"
using namespace pmalloc::literals;
constexpr auto x = 18446744073709551626_i8; // 2^64 + 10
static_assert(x.get() == 10);
int main() { return 0; }
