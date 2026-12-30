# Match guards и fake borrows: #161578 и #160599

Здесь собраны материалы по двум известным upstream-багам borrowck,
связанным с fake borrows в guard'ах `match`. Оба PoC — безопасный Rust
(`#![forbid(unsafe_code)]`), оба бага **не оригинальные**: они найдены
upstream раньше и уже описаны в rust-lang/rust.

## 1. v16 — #161578 (open, актуален и для nightly 1.102)

- Issue: [rust-lang/rust#161578](https://github.com/rust-lang/rust/issues/161578)
  «match guards with unreachable success blocks ignore fake borrows»
  (создан 2026-08-23, на 2026-12-30 всё ещё **open**, labels `P-high`,
  `I-unsound`, `C-bug`, `A-MIR`, `A-patterns`, `T-compiler`).
- PR с исправлением: [#163948](https://github.com/rust-lang/rust/pull/163948)
  (open, `S-waiting-on-review`; включает #161581 и #166092, в описании
  сказано «it fixes #161578»). В проверенном nightly 1.102
  (2026-12-14) исправления ещё нет.
- Исходник: `../../repros/16_match_guard_fake_borrow_null_box.rs`
  (копия для Miri: `../../miri-lab/src/bin/v16_match_guard_fake_borrow_null_box.rs`).
- Miri-лог: `../../miri-results/16_match_guard_fake_borrow_null_box.txt`
  (и копия `miri-logs/v16_stock_nightly_miri.txt`).
- Нативные логи: `native-logs/v16_*`.

### PoC

```rust
#![forbid(unsafe_code)]

fn main() {
    let mut x: Option<Box<u64>> = Some(Box::new(7));
    match x {
        Some(_) if { x = None; false } && return => {}
        Some(b) => println!("{b}"),
        None => println!("none"),
    }
}
```

### Механизм

По описанию в issue: fake reads для fake borrows матчируемого места
вставляются в success-block guard'а, а не в failure-block. В guard'е
`{ x = None; false } && return` правая часть `&& return` расходится,
поэтому success-block guard'а недостижим: fake read в нём не удерживает
fake borrow на `x` живым до конца guard'а (по комментарию в #160599, такой
fake read может удалить ещё `SimplifyCfg`), и присваивание `x = None`
внутри guard'а не отклоняется borrowck. После того как guard вернул
`false`, следующий arm `Some(b)` создаёт by-value binding `b` из уже
записанного `None`: payload `None` (нулевой указатель) читается как
`Box<u64>`. Это UB «null box», а не просто неверное значение.

### Результаты проверки

- Stock nightly Miri 1.102 (`cargo +nightly miri run --quiet --bin v16_match_guard_fake_borrow_null_box`):
  `exit=1`, `error: Undefined Behavior: constructing invalid value of type
  std::boxed::Box<u64>: encountered a null box` в строке `Some(b) => println!("{b}")`.
- Нативно (stable 1.99.0 debug/release и nightly 1.102 debug/release):
  компилируется, затем падает с access violation
  `run_exit=3221225477` (`0xC0000005` / `-1073741819`), без вывода.
- Итог: подтверждённый memory-safety баг в безопасном Rust, затрагивающий
  и stable 1.99.0, и nightly 1.102; известен upstream, не оригинален.

## 2. v17 — #160599 (закрыт, исправлен в nightly 1.102; stable 1.99 затронут)

- Issue: [rust-lang/rust#160599](https://github.com/rust-lang/rust/issues/160599)
  «Assignment in match guard leads to unsoundness» (создан 2026-08-06,
  закрыт 2026-10-23).
- Исправление: [PR #160902](https://github.com/rust-lang/rust/pull/160902)
  «borrowck dataflow: respect borrow shallowness when killing borrows that
  conflict with assignments», milestone `1.101.0`. По описанию PR, он
  исправляет поведение default borrowck и `-Zpolonius=next`, но не трогает
  `-Zpolonius=legacy`. Stable 1.99.0 затронут; nightly 1.102 по умолчанию
  отклоняет код.
- Исходник: `../../repros/17_match_guard_place_assign_null_ref.rs`
  (копия для Miri: `../../miri-lab/src/bin/v17_match_guard_place_assign_null_ref.rs`).
- Логи Miri: `miri-logs/v17_stock_nightly_reject.txt` (stock nightly —
  ошибка компиляции E0510), `miri-logs/v17_polonius_legacy_miri.txt`
  (nightly с `-Zpolonius=legacy` — UB).
- Нативные логи: `native-logs/v17_*`.

### PoC

```rust
#![forbid(unsafe_code)]

fn main() {
    let mut a = (Some(&42u64), 0u8);
    let mut b = (None::<&u64>, 0u8);
    let mut p = &mut a;
    match p.0 {
        Some(_) if { p.1 = 1; p = &mut b; false } => unreachable!(),
        Some(r) => println!("Some arm; p.0 = {:?}; &u64 at {:p}", p.0, r),
        None => unreachable!(),
    }
}
```

### Механизм

По комментарию в issue: `match p.0` матчит place `(*p).0`, поэтому
binding `r` создаётся как `r = ((*p).0 as Some).0`, а не из временной
копии. Guard содержит присваивание `p = &mut b`, меняющее, куда указывает
`p`. Fake borrow на `p`/`(*p).0` должен был предотвратить это, но
borrowck-dataflow при убийстве borrow'ов на присваивании не учитывает
«мелкость» (shallowness) borrow'а, и fake borrow «умирает». Guard
возвращает `false`, после чего arm `Some(r)` читает `((*p).0 as Some).0`
уже из `b.0 == None`: payload `None` трактуется как `&u64`, то есть
получается null-ссылка `0x0`. Нативный вывод печатает её как указатель
(без разыменования), поэтому процесс не падает; разыменование `*r` было
бы UB/падением.

### Результаты проверки

- Stock nightly Miri 1.102 (`verify_miri.py`):
  `error[E0510]: cannot assign p in match guard`, статус `REJECTED`,
  компиляция не проходит (`exit=1`).
- Nightly 1.102 с `RUSTFLAGS=-Zpolonius=legacy`:
  `error: Undefined Behavior: constructing invalid value of type &u64:
  encountered a null reference` в строке `Some(r) => ...`, `exit=1`.
- Нативно:
  - stable 1.99.0 debug и release: печатает
    `Some arm; p.0 = None; &u64 at 0x0`, `run_exit=0`;
  - nightly 1.102 по умолчанию: `compile_exit=1`, E0510;
  - nightly 1.102 с `-Zpolonius=legacy` (debug/release): печатает
    `Some arm; p.0 = None; &u64 at 0x0`, `run_exit=0`.
- Итог: подтверждённый memory-safety баг в безопасном Rust на stable
  1.99.0; в nightly 1.102 исправлен (default borrowck). Известен upstream,
  не оригинален.

## Связь багов

#161578 выделен из комментария к #160599 как отдельный баг с другим
корнем: в #160599 неправильно убивается shallow/fake borrow при
присваивании в guard'е, а в #161578 fake read оказывается в недостижимом
success-block guard'а, из-за чего fake borrow не удерживается живым.
Исправление #160902 закрыло #160599, но #161578 остаётся открытым и
исправляется отдельным PR #163948.
