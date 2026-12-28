// Variant 12: format the stale place directly.
#![forbid(unsafe_code)]

fn main() {
    let mut arr = [[Box::new(42)]];
    println!("{:?}", arr[0][{ let [row] = arr; drop(row); 0 }]);
}
