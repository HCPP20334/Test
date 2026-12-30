// Native crash probe for #162452 (stable 1.99.0; fixed in nightly 1.102):
// the OOB slot read by `pop_front` is interpreted as a `Vec<Vec<u32>>` and
// dropped, which leads to an invalid free / access violation.
#![forbid(unsafe_code)]

use std::collections::VecDeque;

fn main() {
    for n in 1..200usize {
        let v = vec![vec![vec![1u32]]; n];
        let mut it = v.into_iter();
        for _ in &mut it {}
        let mut d: VecDeque<_> = it.collect();
        d.push_back(vec![]);
        let wat = d.pop_front();
        println!(
            "n={n} popped_len={} popped_cap={}",
            wat.as_ref().map_or(0, |x| x.len()),
            wat.as_ref().map_or(0, |x| x.capacity())
        );
        // `wat` is dropped here: if the out-of-bounds slot is interpreted as a
        // Vec, this may invalid-free / crash.
    }
    println!("completed without crash");
}
