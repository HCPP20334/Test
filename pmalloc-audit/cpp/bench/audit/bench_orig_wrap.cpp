// Build-time wrapper: compiles original bench_cmp.cpp against the ORIGINAL
// header snapshot (original/pmalloc_win.hpp) because quote include resolves
// relative to the included file's directory.
#include "../../../original/bench_cmp.cpp"
