// Literal overflow repro against the ORIGINAL header snapshot.
// Expected on original: compiles cleanly (values wrap modulo 2^64).
// Expected on fixed header (cpp/bench/pmalloc_win.hpp): static_assert rejection.
#include "../../../original/pmalloc_win.hpp"
using namespace pmalloc::literals;
constexpr auto a = 18446744073709551616_u64; // 2^64   -> wraps to 0
constexpr auto b = 18446744073709551621_i32; // 2^64+5 -> wraps to 5
constexpr auto c = 18446744073709551626_i8;  // 2^64+10 -> wraps to 10
static_assert(a.get() == 0);
static_assert(b.get() == 5);
static_assert(c.get() == 10);
int main() { return 0; }
