// Variant 7: move the second row, then borrow the first element of that row.
#![forbid(unsafe_code)]

fn main() {
    let mut arr = [[Box::new(1)], [Box::new(42)]];
    let alias = &mut arr[1][{ let [_, row] = arr; drop(row); 0 }];
    println!("{}", **alias);
}
