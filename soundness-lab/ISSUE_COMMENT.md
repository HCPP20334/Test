# Draft comment for rust-lang/rust#160525

Additional reproducers for the same `ConstantIndex` vs `Index` partial-move hole.
All compile on `rustc 1.99.0 (b940084d7 2026-09-28)` and
`rustc 1.102.0-nightly (995a63205 2026-12-14)`, and all report UB under
Miri 0.1.0 (`dangling box (use-after-free)`). Every file contains
`#![forbid(unsafe_code)]`.

Shared reference instead of `&mut`:

```rust
fn main() {
    let arr = [[Box::new(42)]];
    let alias = &arr[0][{ let [row] = arr; drop(row); 0 }];
    println!("{}", **alias);
}
```

No explicit `drop`; `row` dies at the end of the index block:

```rust
fn main() {
    let mut arr = [[Box::new(42)]];
    let alias = &mut arr[0][{ let [row] = arr; 0 }];
    println!("{}", **alias);
}
```

The indexed array is a struct field, and the move is a struct pattern:

```rust
struct Wrapper { a: [[Box<i32>; 1]; 1] }

fn main() {
    let mut w = Wrapper { a: [[Box::new(42)]] };
    let alias = &mut w.a[0][{
        let Wrapper { a: [row] } = w;
        drop(row);
        0
    }];
    println!("{}", **alias);
}
```

No `alias` binding needed — calling `.clone()` directly on the stale place is enough:

```rust
fn main() {
    let mut arr = [[Box::new(42)]];
    let cloned = arr[0][{ let [row] = arr; drop(row); 0 }].clone();
    println!("{}", *cloned);
}
```

Also accepted and UB under Miri: triple-nested arrays, `let [_, row] = arr`
moving a non-zero row and indexing `arr[1][...]`, borrowing `.v` of the dead
element, `if let` / `match` inside the index expression, and passing the place
straight to `println!("{:?}", ...)`.

A local collection of 12 minimal reproducers and Miri output is at:
https://github.com/HCPP20334/Test/tree/main/soundness-lab
