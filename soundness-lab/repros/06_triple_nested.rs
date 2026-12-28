// Variant 6: triple-nested array, stale reference to the deepest box.
#![forbid(unsafe_code)]

fn main() {
    let mut arr = [[[Box::new(42)]]];
    let alias = &mut arr[0][0][{ let [row] = arr; drop(row); 0 }];
    println!("{}", **alias);
}
