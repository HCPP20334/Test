// Print-only variant of repro v15 (#162452): shows the bogus value returned by
// `pop_front` on stable 1.99.0 without an assertion.
#![forbid(unsafe_code)]

use std::collections::VecDeque;

fn main() {
    let mut it = vec![1u32, 2, 3].into_iter();
    while it.next().is_some() {}
    let mut d: VecDeque<u32> = it.collect();
    d.push_back(42);
    let x = d.pop_front();
    println!("pop_front = {:?}", x);
}
