use std::cmp::Ordering;
use std::sync::atomic::{AtomicIsize, Ordering as O};
use std::panic::{catch_unwind, AssertUnwindSafe};
use std::collections::BTreeMap;

static CNT: AtomicIsize = AtomicIsize::new(0);
static PANIC_AT: AtomicIsize = AtomicIsize::new(-1);
static DROP_V: AtomicIsize = AtomicIsize::new(0);
static DOUBLE: AtomicIsize = AtomicIsize::new(0);

#[derive(Debug)]
struct Val(Box<i32>, i32);
impl Drop for Val { fn drop(&mut self) {
    let c = DROP_V.fetch_add(1, O::SeqCst);
    if c < 0 { }
    // We can't index counts here easily; print if boxing pointer? skip
}}

#[derive(Debug, Clone)]
struct Key(i32);
impl PartialEq for Key { fn eq(&self, o:&Self)->bool { self.0==o.0 } }
impl Eq for Key {}
impl PartialOrd for Key { fn partial_cmp(&self,o:&Self)->Option<Ordering>{Some(self.cmp(o))} }
impl Ord for Key { fn cmp(&self, o:&Self)->Ordering {
    let c = CNT.fetch_add(1, O::SeqCst);
    let pa = PANIC_AT.load(O::SeqCst);
    if c == pa { panic!("comparator panic at call {}: {} vs {}", c, self.0, o.0); }
    self.0.cmp(&o.0)
}}

fn main() {
    let args: Vec<String> = std::env::args().collect();
    let nsize: i32 = args.get(1).map(|s| s.parse().unwrap()).unwrap_or(100);
    let pat: isize = args.get(2).map(|s| s.parse().unwrap()).unwrap_or(-2);
    let mut map: BTreeMap<Key, Box<i32>> = BTreeMap::new();
    for i in 0..nsize { map.insert(Key(i), Box::new(i)); }
    CNT.store(0, O::SeqCst);
    PANIC_AT.store(pat, O::SeqCst);
    let r = catch_unwind(AssertUnwindSafe(|| {
        let right = map.split_off(&Key(nsize/2));
        println!("split ok: right len {}", right.len());
        drop(right);
    }));
    println!("catch result err={} comparisons={} map.len={}", r.is_err(), CNT.load(O::SeqCst), map.len());
    eprintln!("dropping map");
    drop(map);
    eprintln!("map dropped ok");
}

