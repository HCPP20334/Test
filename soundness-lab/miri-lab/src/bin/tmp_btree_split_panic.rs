use std::cmp::Ordering;
use std::sync::atomic::{AtomicIsize, Ordering as O};
use std::panic::{catch_unwind, AssertUnwindSafe};
use std::collections::BTreeMap;
use std::collections::btree_map::IntoIter;

static CNT: AtomicIsize = AtomicIsize::new(0);
static PANIC_AT: AtomicIsize = AtomicIsize::new(-1);

#[derive(Debug, Clone)]
struct Key(i32);
impl PartialEq for Key { fn eq(&self, o:&Self)->bool { self.0==o.0 } }
impl Eq for Key {}
impl PartialOrd for Key { fn partial_cmp(&self,o:&Self)->Option<Ordering>{Some(self.cmp(o))} }
impl Ord for Key { fn cmp(&self, o:&Self)->Ordering {
    let c = CNT.fetch_add(1, O::SeqCst);
    if c == PANIC_AT.load(O::SeqCst) { panic!("comparator panic at call {}", c); }
    self.0.cmp(&o.0)
}}

fn env(name: &str, default: isize) -> isize {
    std::env::var(name).ok().and_then(|s| s.parse().ok()).unwrap_or(default)
}

fn arg(i: usize, default: isize) -> isize {
    std::env::args().nth(i).and_then(|s| s.parse().ok()).unwrap_or(default)
}

fn main() {
    let size = arg(1, 100);
    let pat = arg(2, 2);
    let mut map: BTreeMap<Key, Box<i32>> = BTreeMap::new();
    for i in 0..size { map.insert(Key(i as i32), Box::new(i as i32)); }
    CNT.store(0, O::SeqCst);
    PANIC_AT.store(pat, O::SeqCst);
    let r = catch_unwind(AssertUnwindSafe(|| {
        let right = map.split_off(&Key((size/2) as i32));
        println!("split ok right.len={}", right.len());
        drop(right);
    }));
    println!("caught_err={} comparisons={} map.len={}", r.is_err(), CNT.load(O::SeqCst), map.len());
    // Avoid catch_unwind on drop so Miri reports the first UB directly.
    drop(map);
    println!("done");
}
