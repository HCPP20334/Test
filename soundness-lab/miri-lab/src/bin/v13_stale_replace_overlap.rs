// Variant 13 (own UAF): stale &mut -> mem::replace -> overlapping Box ->
// UAF write and double free. Safe Rust only.
#![forbid(unsafe_code)]

fn main() {
    // Allocate the replacement while the original Box is still alive,
    // so it cannot reuse the chunk we are about to free.
    let replacement = Box::new(7i32);

    let mut arr = [[Box::new(42i32)]];
    let alias = &mut arr[0][{ let [row] = arr; drop(row); 0 }];

    // `replace` reads the stale Box out of the dead slot.
    // `old` is a safe Box pointing to the allocation freed by `drop(row)`.
    let mut old = std::mem::replace(alias, replacement);

    // A later allocation reuses the freed chunk: `old` and `other` overlap.
    let other = Box::new(1000i32);

    println!("before: old = {}, other = {}", *old, *other);

    // UAF write: changes `other` through `old`.
    *old = 0x41414141;

    println!("after:  other = {}", *other);
}
