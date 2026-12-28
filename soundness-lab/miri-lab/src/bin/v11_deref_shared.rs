// Variant 11: shared reborrow of the stale box via deref.
#![forbid(unsafe_code)]

fn main() {
    let arr = [[Box::new(42)]];
    let alias = &*arr[0][{ let [row] = arr; drop(row); 0 }];
    println!("{}", *alias);
}
