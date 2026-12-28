use std::collections::BTreeMap;
use std::panic::{catch_unwind, AssertUnwindSafe};
use std::sync::atomic::{AtomicUsize, Ordering};

static COUNTS: [AtomicUsize; 200] = [const { AtomicUsize::new(0) }; 200];

#[derive(Debug)]
struct D { id: usize, panic_on_drop: bool, is_key: bool }
impl Drop for D {
    fn drop(&mut self) {
        let c = COUNTS[self.id].fetch_add(1, Ordering::SeqCst);
        if self.panic_on_drop && c == 0 {
            panic!("drop panic id={} key={}", self.id, self.is_key);
        }
    }
}
impl PartialEq for D { fn eq(&self, o: &Self) -> bool { self.id == o.id } }
impl Eq for D {}
impl PartialOrd for D { fn partial_cmp(&self, o: &Self) -> Option<std::cmp::Ordering> { Some(self.cmp(o)) } }
impl Ord for D { fn cmp(&self, o: &Self) -> std::cmp::Ordering { self.id.cmp(&o.id) } }

fn run(size: usize, panic_point: usize, panic_in_key: bool) {
    for c in &COUNTS { c.store(0, Ordering::SeqCst); }
    let res = catch_unwind(AssertUnwindSafe(|| {
        let mut map = BTreeMap::new();
        for i in 0..size {
            let k = D { id: i, panic_on_drop: panic_in_key && i == panic_point, is_key: true };
            let v = D { id: 100 + i, panic_on_drop: !panic_in_key && i == panic_point, is_key: false };
            map.insert(k, v);
        }
        drop(map);
    }));
    let mut bad = vec![];
    for i in 0..size {
        let kc = COUNTS[i].load(Ordering::SeqCst);
        let vc = COUNTS[100+i].load(Ordering::SeqCst);
        if kc != 1 || vc != 1 { bad.push((i, kc, vc)); }
    }
    println!("size={} point={} key={} panicked={} bad={:?}", size, panic_point, panic_in_key, res.is_err(), &bad[..bad.len().min(10)]);
}

fn main() {
    for size in [1usize, 12, 89] {
        for p in [0usize, size/2, size-1] {
            run(size, p, true);
            run(size, p, false);
        }
    }
}
