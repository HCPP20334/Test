#![forbid(unsafe_code)]
use std::cell::RefCell;

fn main() {
    let c = RefCell::new(Some(Box::new(1i32)));
    let mut n = 0;
    while let Some(r) = c.borrow_mut().as_mut() && { n += 1; n < 3 } {
        **r += 1;
        if n == 1 {
            let s = c.borrow();
            println!("{}", s.as_ref().unwrap());
        }
    }
    println!("end n={}", n);
}
