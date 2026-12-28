#![forbid(unsafe_code)]

use std::collections::HashMap;

fn main() {
    let mut m: HashMap<i32, Box<i32>> = (1..=6).map(|i| (i, Box::new(i * 10))).collect();
    {
        let mut it = m.drain();
        let (_k, v) = it.next().unwrap();
        drop(v);
        std::mem::forget(it);
    }
    println!("len = {}", m.len());
    for (k, v) in &m {
        println!("{} {}", k, **v);
    }
    for i in 10..20 {
        m.insert(i, Box::new(i));
    }
    println!("done {}", m.len());
}
