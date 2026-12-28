// Variant 14 (own UAF, different mechanism): NLL two-phase borrow liveness
// hole in a loop lets &mut and & alias, so a Box is freed while a reference
// into it is still used. Safe Rust only, stable compiler.
//
// Related upstream bug: rust-lang/rust#166316 (and #160598).
#![forbid(unsafe_code)]

fn cond() -> bool {
    std::hint::black_box(true)
}

fn main() {
    let mut v: Option<Box<i32>> = Some(Box::new(42));
    let mut n = 0;
    loop {
        let mut r: Option<&mut Box<i32>> = None;
        'b: {
            r = Some(v.insert(match cond() {
                false => break 'b,
                true => Box::new(1337),
            }));
            n += 1;
            if n > 1 {
                return;
            }
        }

        // Borrow checker thinks `r` is no longer active here, so it allows
        // a shared reference into `v` while `r` is still live.
        let inner: &i32 = v.as_ref().unwrap();

        // Free the Box that `inner` points into...
        drop(std::mem::replace(r.unwrap(), Box::new(9999)));

        // ...then read freed memory through `inner` (UAF).
        println!("inner = {}", *inner);
    }
}
