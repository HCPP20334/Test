#![forbid(unsafe_code)]

use std::rc::{Rc, Weak};

#[derive(Debug)]
struct Value {
    number: i32,
}

fn main() {
    let strong = Rc::new(Value { number: 42 });
    let weak: Weak<Value> = Rc::downgrade(&strong);

    assert_eq!(strong.number, 42);
    drop(strong);

    // A stale weak handle cannot expose freed storage: upgrade returns None.
    assert!(weak.upgrade().is_none());
    println!("PASS: object was dropped; stale Weak handle cannot access it");
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn weak_handle_does_not_keep_value_alive() {
        let strong = Rc::new(Value { number: 7 });
        let weak = Rc::downgrade(&strong);
        assert_eq!(weak.upgrade().expect("value should be alive").number, 7);

        drop(strong);

        assert!(weak.upgrade().is_none());
    }
}
