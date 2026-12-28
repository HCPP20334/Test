// Variant 3: no explicit drop(row); row is dropped at the end of the block.
#![forbid(unsafe_code)]

fn main() {
    let mut arr = [[Box::new(42)]];
    let alias = &mut arr[0][{ let [row] = arr; 0 }];
    println!("{}", **alias);
}
