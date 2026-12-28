// Negative compile probe for the FIXED header: must NOT compile.
// (Against original/pmalloc_win.hpp it compiled with exit 0 and values 0/5/10.)
#include "../pmalloc_win.hpp"
using namespace pmalloc::literals;
// 2^64 wrapped to 0 in unsigned long long in old parse_digits; _u64 had no check
constexpr auto x = 18446744073709551616_u64;
static_assert(x.get() == 0);
// 2^64 + 5 wrapped to 5; bypassed the _i32 overflow static_assert
constexpr auto y = 18446744073709551621_i32;
static_assert(y.get() == 5);
// 2^64 + 10 wrapped to 10; bypassed _i8 check
constexpr auto z = 18446744073709551626_i8;
static_assert(z.get() == 10);
int main() { return 0; }
