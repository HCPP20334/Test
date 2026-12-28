# Let-chain / временные заимствования: probes lc01–lc06

Проект-пробник `probe2024` (edition 2024) запускался под
`cargo +nightly miri run` (nightly 1.102.0, Miri 0.1.0) скриптом `probe.py`.
Компилируемые варианты проверялись на UB; ошибки компиляции фиксировались как
отклонённые borrowck.

| Файл | Идея | Результат |
|---|---|---|
| `lc01_mutate.rs` | `if let Some(r) = v.as_mut() && { drop(v.take()); true }` | `E0499`: cannot borrow `v` as mutable more than once |
| `lc02_two_lets.rs` | два `if let Some(...) = v.as_mut()` в одной цепочке | `E0499`: cannot borrow `v` as mutable more than once |
| `lc03_refcell_guard.rs` | `RefCell::borrow_mut()` в условии и повторный `borrow_mut()` в теле | runtime panic `RefCell already borrowed` |
| `lc04_refcell_shared.rs` | `borrow_mut()` в условии и `borrow()` в следующем `let` | runtime panic `RefCell already mutably borrowed` |
| `lc05_while_chain.rs` | `while let` с `RefCell`, затем вложенный `borrow()` | runtime panic `RefCell already mutably borrowed` |
| `lc06_closure_mut.rs` | `RefCell`-обёртка, мутирующая через `borrow_mut()` во время активного заимствования | runtime panic `RefCell already borrowed` |

Ни один вариант не дал UB/use-after-free. Логи прогонов — в `results/`.
