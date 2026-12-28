// Variant 2: shared alias instead of &mut.
#![forbid(unsafe_code)]

fn main() {
    let arr = [[Box::new(42)]];
    let alias = &arr[0][{ let [row] = arr; drop(row); 0 }];
    println!("{}", **alias);
}
