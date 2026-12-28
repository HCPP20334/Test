// Variant 9: move happens in an if-let inside the index expression.
#![forbid(unsafe_code)]

fn main() {
    let mut arr = [[Box::new(42)]];
    let alias = &mut arr[0][{
        if let [row] = arr {
            drop(row);
        }
        0
    }];
    println!("{}", **alias);
}
