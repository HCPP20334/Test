// Variant 16 (known upstream bug, non-original): rust-lang/rust#161578.
//
// A match guard whose success block is unreachable (`&& return`) makes the
// fake read of the fake borrow disappear, so the guard can overwrite the
// scrutinee. The next arm then reads `None`'s payload as `Box<u64>`
// (null box). Safe Rust; fails on stable 1.99.0 and nightly 1.102
// (2026-12-14). Upstream issue is still open as of 2026-12-30.
//
// Miri (stock nightly 1.102): UB "encountered a null box" at `Some(b)`.
// Native stable/nightly: access violation, exit -1073741819.
#![forbid(unsafe_code)]

fn main() {
    let mut x: Option<Box<u64>> = Some(Box::new(7));
    match x {
        Some(_) if { x = None; false } && return => {}
        Some(b) => println!("{b}"),
        None => println!("none"),
    }
}
