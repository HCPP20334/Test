#![forbid(unsafe_code)]

fn main() {
    let mut v: Option<Box<i32>> = Some(Box::new(1));
    if let Some(r) = v.as_mut() && let Some(s) = v.as_mut() {
        **r = 2;
        **s = 3;
        println!("{} {}", **r, **s);
    }
}
