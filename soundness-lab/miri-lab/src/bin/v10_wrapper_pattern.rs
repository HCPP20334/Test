// Variant 10: move through a struct pattern, then index the dead array field.
#![forbid(unsafe_code)]

struct Wrapper {
    a: [[Box<i32>; 1]; 1],
}

fn main() {
    let mut w = Wrapper { a: [[Box::new(42)]] };
    let alias = &mut w.a[0][{
        let Wrapper { a: [row] } = w;
        drop(row);
        0
    }];
    println!("{}", **alias);
}
