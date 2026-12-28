#![forbid(unsafe_code)]

fn main() {
    let mut v: Option<Box<i32>> = Some(Box::new(1));
    if let Some(r) = v.as_mut() && { drop(v.take()); true } {
        println!("{}", **r);
        **r = 7;
        println!("{}", **r);
    }
}
