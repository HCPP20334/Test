// Variant 1 (baseline from rust-lang/rust#160525): mutable alias.
#![forbid(unsafe_code)]

fn main() {
    let mut arr = [[Box::new(42)]];
    let alias = &mut arr[0][{ let [row] = arr; drop(row); 0 }];
    println!("{}", **alias);
}
