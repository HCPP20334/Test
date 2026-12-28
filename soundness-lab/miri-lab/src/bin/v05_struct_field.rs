// Variant 5: the indexed array is a struct field.
#![forbid(unsafe_code)]

struct Wrapper {
    a: [[Box<i32>; 1]; 1],
}

fn main() {
    let mut w = Wrapper { a: [[Box::new(42)]] };
    let alias = &mut w.a[0][{ let [row] = w.a; drop(row); 0 }];
    println!("{}", **alias);
}
