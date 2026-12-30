// Variant 17 (known upstream bug, non-original): rust-lang/rust#160599,
// fixed by PR #160902 (milestone 1.101.0).
//
// Assignment in a match guard changes where `p` points after the by-value
// binding `r` was created from the place `p.0`; `r` then reads the
// uninitialized payload of `b.0` as `&u64` (null reference). Safe Rust.
// Accepted by stable 1.99.0; nightly 1.102 rejects it by default (E0510).
// Nightly still accepts it with `-Zpolonius=legacy`, where Miri reports
// "encountered a null reference".
#![forbid(unsafe_code)]

fn main() {
    let mut a = (Some(&42u64), 0u8);
    let mut b = (None::<&u64>, 0u8);
    let mut p = &mut a;
    match p.0 {
        Some(_) if { p.1 = 1; p = &mut b; false } => unreachable!(),
        Some(r) => println!("Some arm; p.0 = {:?}; &u64 at {:p}", p.0, r),
        None => unreachable!(),
    }
}
