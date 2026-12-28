#![forbid(unsafe_code)]
use std::cell::RefCell;

fn main() {
    let c = RefCell::new(Some(Box::new(1i32)));
    if let Some(r) = c.borrow_mut().as_mut() && { c.borrow_mut().take(); true } {
        println!("{}", **r);
        **r = 9;
        println!("{}", **r);
    }
}
