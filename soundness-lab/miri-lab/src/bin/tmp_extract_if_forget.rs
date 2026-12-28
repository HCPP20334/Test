#![forbid(unsafe_code)]

fn main() {
    let mut v = vec![Box::new(1), Box::new(2), Box::new(3), Box::new(4)];
    {
        let mut it = v.extract_if(.., |x| **x % 2 == 1);
        let first = it.next().unwrap();
        drop(first);
        std::mem::forget(it);
    }
    println!("len = {}", v.len());
    for x in &v {
        println!("{}", **x);
    }
    v.push(Box::new(5));
    println!("done {}", v.len());
}
