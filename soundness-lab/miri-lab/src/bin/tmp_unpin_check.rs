#![forbid(unsafe_code)]

use std::marker::PhantomPinned;
use std::mem::ManuallyDrop;
use std::pin::Pin;

fn assert_unpin<T: Unpin>() {}

fn main() {
    assert_unpin::<ManuallyDrop<PhantomPinned>>();
    let p = Box::pin(ManuallyDrop::new(PhantomPinned));
    let mut md = Pin::into_inner(p);
    let _x: PhantomPinned = ManuallyDrop::take(&mut md);
}
