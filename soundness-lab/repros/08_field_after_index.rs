// Variant 8: borrow a field of the dead element after the stale index.
#![forbid(unsafe_code)]

struct Pair {
    v: Box<i32>,
}

fn main() {
    let mut arr = [[Pair { v: Box::new(42) }]];
    let alias = &mut arr[0][{ let [row] = arr; drop(row); 0 }].v;
    println!("{}", **alias);
}
