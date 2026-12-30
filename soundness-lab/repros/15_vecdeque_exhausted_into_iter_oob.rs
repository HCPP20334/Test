// Variant 15 (known upstream bug, non-original): rust-lang/rust#162452,
// fixed by PR #162462 (milestone 1.100.0).
//
// Collecting an exhausted `vec::IntoIter` (original `Vec` had len == cap)
// into `VecDeque` yields `head == capacity` with `len == 0`. `push_back(42)`
// writes 42 to buffer[0], but `pop_front` reads the out-of-bounds slot
// buffer[capacity] instead of 42. Safe Rust, stable 1.99.0.
//
// Stock nightly 1.102 already contains the fix, so stock nightly Miri prints
// NO_UB. The UB proof uses a custom Miri sysroot built from stable-1.99
// `into_vecdeque`/`from_contiguous_raw_parts_in`; see
// audit/vecdeque_into_iter/README.md.
#![forbid(unsafe_code)]

use std::collections::VecDeque;

fn main() {
    let mut it = vec![1u32, 2, 3].into_iter();
    assert_eq!(it.next(), Some(1));
    assert_eq!(it.next(), Some(2));
    assert_eq!(it.next(), Some(3));
    assert_eq!(it.next(), None);

    // Stable 1.99: head == cap == 3, len == 0.
    let mut d: VecDeque<u32> = it.collect();
    d.push_back(42);

    // Stable 1.99: OOB read at buffer[3]; returns garbage instead of 42.
    let x = d.pop_front();
    assert_eq!(x, Some(42));
}
