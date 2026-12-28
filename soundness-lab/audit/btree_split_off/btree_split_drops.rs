use std::cmp::Ordering;
use std::collections::BTreeMap;
use std::panic::{catch_unwind, AssertUnwindSafe};
use std::sync::atomic::{AtomicIsize, AtomicUsize, Ordering as O};

const MAX: usize = 6005;
static V_DROPS: [AtomicUsize; MAX] = [const { AtomicUsize::new(0) }; MAX];
static K_DROPS: [AtomicUsize; MAX] = [const { AtomicUsize::new(0) }; MAX];
static CNT: AtomicIsize = AtomicIsize::new(0);
static PANIC_AT: AtomicIsize = AtomicIsize::new(-1);
static DOUBLES: AtomicUsize = AtomicUsize::new(0);

struct K { ord: usize, id: usize }
impl PartialEq for K { fn eq(&self, o:&Self)->bool { self.ord==o.ord } }
impl Eq for K {}
impl PartialOrd for K { fn partial_cmp(&self,o:&Self)->Option<Ordering>{Some(self.cmp(o))} }
impl Ord for K { fn cmp(&self, o:&Self)->Ordering {
    let c = CNT.fetch_add(1, O::SeqCst);
    if c == PANIC_AT.load(O::SeqCst) { panic!("cmp panic"); }
    self.ord.cmp(&o.ord)
}}
impl Drop for K { fn drop(&mut self) {
    let c = K_DROPS[self.id].fetch_add(1, O::SeqCst) + 1;
    if c > 1 { let d = DOUBLES.fetch_add(1, O::SeqCst) + 1; eprintln!("DOUBLE_KEY id={} ord={} n={} d={}", self.id, self.ord, c, d); }
}}
struct V(usize);
impl Drop for V { fn drop(&mut self) {
    let c = V_DROPS[self.0].fetch_add(1, O::SeqCst) + 1;
    if c > 1 { let d = DOUBLES.fetch_add(1, O::SeqCst) + 1; eprintln!("DOUBLE_VAL id={} n={} d={}", self.0, c, d); }
}}

fn main() {
    std::panic::set_hook(Box::new(|_| {}));
    let a: Vec<String> = std::env::args().collect();
    let size: usize = a[1].parse().unwrap();
    let pat: isize = a[2].parse().unwrap();
    let key: usize = a.get(3).map(|s| s.parse().unwrap()).unwrap_or(size/2);
    let mut map: BTreeMap<K, V> = BTreeMap::new();
    for i in 0..size { map.insert(K { ord: i, id: i }, V(i)); }
    CNT.store(0, O::SeqCst);
    PANIC_AT.store(pat, O::SeqCst);
    let r = catch_unwind(AssertUnwindSafe(|| {
        let right = map.split_off(&K { ord: key, id: size + 1 });
        drop(right);
    }));
    eprintln!("STATE err={} cmp={} len={}", r.is_err(), CNT.load(O::SeqCst), map.len());
    drop(map);
    eprintln!("DONE doubles={}", DOUBLES.load(O::SeqCst));
}
