#![forbid(unsafe_code)]
use std::cell::RefCell;

struct W(RefCell<Option<Box<i32>>>);
impl W {
    fn get(&self) -> Option<&i32> {
        // SAFETY-free: need to return ref tied to self while guard drops -> impossible normally
        None
    }
    fn touch(&self) -> bool {
        let mut g = self.0.borrow_mut();
        *g = Some(Box::new(77));
        true
    }
}

fn main() {
    let w = W(RefCell::new(Some(Box::new(1))));
    if let Some(r) = w.0.borrow_mut().as_mut() && w.touch() {
        println!("{}", **r);
    }
    let _ = w.get();
}
