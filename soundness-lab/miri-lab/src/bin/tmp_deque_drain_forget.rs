#![forbid(unsafe_code)]

use std::collections::VecDeque;

fn main() {
    let mut v: VecDeque<Box<i32>> = (1..=6).map(Box::new).collect();
    {
        let mut it = v.drain(1..4);
        let first = it.next().unwrap();
        drop(first);
        std::mem::forget(it);
    }
    println!("len = {}", v.len());
    for x in &v {
        println!("{}", **x);
    }
    for i in 7..12 {
        v.push_back(Box::new(i));
    }
    println!("done {}", v.len());
}
