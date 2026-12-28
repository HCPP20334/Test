// Variant 4: method call directly on the stale place, no alias variable.
#![forbid(unsafe_code)]

fn main() {
    let mut arr = [[Box::new(42)]];
    let cloned = arr[0][{ let [row] = arr; drop(row); 0 }].clone();
    println!("{}", *cloned);
}
