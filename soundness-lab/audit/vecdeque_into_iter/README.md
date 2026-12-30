# `VecDeque::from_iter(vec::IntoIter)` — OOB-чтение и порча кучи (известный #162452)

Здесь лежат материалы по багу stable 1.99.0, найденному при аудите
`VecDeque`/`vec::IntoIter`: сборка `VecDeque` из полностью исчерпанного
`vec::IntoIter` нарушает инвариант `head < capacity`, после чего
`pop_front()` читает элемент за границей аллокации.

**Статус:** известный upstream-баг
[rust-lang/rust#162452](https://github.com/rust-lang/rust/issues/162452)
(открыт и закрыт 2026-09-08), исправлен
[PR #162462](https://github.com/rust-lang/rust/pull/162462)
(milestone `1.100.0`, коммит `8bd0a5aff26444b137b61a0cb12a1fec67b8dcc7`).
В nightly 1.102 (2026-12-14) исправление уже есть. Результат **не
оригинальный**: это независимое воспроизведение и Miri-подтверждение
известной ошибки.

## Файлы

- `../../repros/15_vecdeque_exhausted_into_iter_oob.rs` — минимальный PoC
  (`#![forbid(unsafe_code)]`, stable 1.99.0):
  `vec![1u32, 2, 3].into_iter()` полностью исчерпывается, собирается в
  `VecDeque`, затем `push_back(42)` и `pop_front()`.
- `../../miri-lab/src/bin/v15_vecdeque_exhausted_into_iter_oob.rs` — тот же
  исходник для `verify_miri.py`.
- `../../miri-results/15_vecdeque_exhausted_into_iter_oob.txt` — вывод stock
  nightly Miri (пусто, `exit=0`: в nightly баг уже исправлен).
- `crash_probe_nested_vec.rs` — нативный crash-пробник с
  `Vec<Vec<Vec<u32>>>`: OOB-значение интерпретируется как `Vec` и
  уничтожается, что приводит к invalid free / access violation.
- `print_variant.rs` — вариант без `assert_eq!`, печатающий значение
  `pop_front()`.
- `miri-logs/v15_stable199_sysroot_miri.txt` — UB-вывод Miri с custom
  sysroot, где в ночную библиотеку возвращены stable-1.99 версии
  `into_vecdeque` и `from_contiguous_raw_parts_in`.
- `miri-logs/v15_stock_nightly_miri.txt` — зафиксированная команда и
  `exit=0` для stock nightly Miri (вывод пустой).
- `native-logs/` — вывод нативных прогонов stable 1.99.0 и nightly 1.102
  (debug/release), с кодами возврата.

## Механизм

Пути и строки — по `rust-src` stable 1.99.0
(`...\toolchains\stable-x86_64-pc-windows-msvc\lib\rustlib\src\rust\library\`).

1. `vec![1u32, 2, 3]` имеет `len == cap == 3`. После трёх `next()` и
   `None` указатели `vec::IntoIter` находятся в конце буфера:
   `ptr == end == buf + cap`, `len == 0`.
2. `vec::IntoIter::into_vecdeque` (`alloc\src\vec\into_iter.rs:209-233`)
   для не-ZST вычисляет
   `initialized = ptr.offset_from_unsigned(buf)..end.offset_from_unsigned(buf)`
   (строка 226) и передаёт в
   `VecDeque::from_contiguous_raw_parts_in(buf, 3..3, 3, alloc)`.
3. `from_contiguous_raw_parts_in`
   (`alloc\src\collections\vec_deque\mod.rs:929-947`) проверяет только
   `initialized.start <= initialized.end` и `initialized.end <= capacity`
   и строит `VecDeque { head: 3, len: 0, cap: 3 }`. Нарушен внутренний
   инвариант `head < cap` (исключение — `head == cap == 0`).
4. `push_back(42)` пишет элемент в `wrap_add(head, len) =
   wrap_index(3, 3) = 0`, т.е. в `buffer[0]`, и ставит `len = 1`.
5. `pop_front()` (`mod.rs:2197-2209`) берёт `old_head = self.head == 3`,
   сдвигает `head = to_wrapped_index(1)` и вызывает
   `buffer_read(old_head)` (`mod.rs:208-210`):
   `ptr::read(self.ptr().add(3))` — чтение 4 байт по смещению 12 в
   12-байтовой аллокации. Возвращается мусор из-за границы буфера, а
   записанный `42` остаётся в `buffer[0]`.
6. Если `T` — владеющий тип (`Vec`, `Box` и т.п.), мусор из OOB-слота
   трактуется как значение `T` и уничтожается: invalid free / порча кучи /
   падение процесса.

Дополнительное проявление из upstream-issue: если после `collect()` с
`head == cap` заполнить дек до `len == cap` без реаллокации, то путь
`to_physical_idx(len)` вызывает `wrap_index(2 * cap, cap)`, и в std с
`debug_assertions` срабатывает `debug_assert!` в `wrap_index`
(`mod.rs:3694-3699`).

## Исправление в nightly

В nightly 1.102 (и в PR #162462):

- `alloc\src\vec\into_iter.rs:217`:
  `let initialized = if T::IS_ZST || this.len() == 0 { 0..this.len() } else { ... };`
  — для пустого итератора диапазон нормализуется в `0..0`;
- `alloc\src\collections\vec_deque\mod.rs:962-964` добавлены precondition
  и `debug_assert!(initialized.start == 0 && capacity == 0 || initialized.start < capacity)`.

Поэтому stock nightly Miri на `repros/15_*` не находит UB: код там уже
исправлен.

## Нативные прогоны

`repros/15_vecdeque_exhausted_into_iter_oob.rs`:

| Сборка | Результат |
|---|---|
| stable 1.99 debug | `assertion left == right failed`, `left: Some(0)` (значение heap-dependent), `right: Some(42)`, `run_exit=101` |
| stable 1.99 release (`-O`) | аварийное завершение без сообщения, `run_exit=3221225501` (`0xC000001D`) — следствие UB-оптимизации |
| nightly 1.102 debug | `compile_exit=0`, `run_exit=0` |

`print_variant.rs`:

| Сборка | `pop_front()` |
|---|---|
| stable 1.99 debug | `Some(3997800)` (heap-dependent) |
| stable 1.99 release | `Some(32761)` (heap-dependent) |
| nightly 1.102 debug/release | `Some(42)` |

`crash_probe_nested_vec.rs` (`Vec<Vec<Vec<u32>>>`, `n in 1..200`):

- stable 1.99 debug/release: печатает мусорные `popped_len`/`popped_cap`
  на `n=1` (например, `17170334361845837` / `9223403153448308683`) и
  падает с `run_exit=3221225477` (`0xC0000005`, access violation);
- nightly 1.102 debug/release: все 199 итераций печатают
  `popped_len=0 popped_cap=0`, затем `completed without crash`,
  `run_exit=0`.

Точные логи — в `native-logs/`.

## Miri

### Stock nightly 1.102

```powershell
cd D:\Test\soundness-lab
python verify_miri.py 15_vecdeque_exhausted_into_iter_oob
```

Результат: `NO_UB(exit=0)`, файл
`miri-results/15_vecdeque_exhausted_into_iter_oob.txt` пуст. Это ожидаемо:
в nightly баг исправлен.

### Custom sysroot со stable-1.99 функциями

Miri не умеет напрямую использовать std от stable, поэтому в копию
nightly-исходников библиотеки были возвращены stable-1.99 версии
`into_vecdeque` и `from_contiguous_raw_parts_in` (остальной код —
nightly 1.102). Sysroot собран через `cargo +nightly miri setup`:

```powershell
$env:MIRI_LIB_SRC = "$env:TEMP\opencode\vecdeque-rustsrc\library"
$env:MIRI_SYSROOT = "$env:TEMP\opencode\vecdeque-sysroot"
cargo +nightly miri setup

cd D:\Test\soundness-lab\miri-lab
$env:CARGO_TARGET_DIR = "$env:TEMP\opencode\vecdeque-miri-lab-target"
cargo +nightly miri run --quiet --bin v15_vecdeque_exhausted_into_iter_oob
```

Результат (`miri-logs/v15_stable199_sysroot_miri.txt`, `exit=1`):

```text
error: Undefined Behavior: memory access failed: attempting to access 4 bytes, but got alloc215+0xc which is at or beyond the end of the allocation of size 12 bytes
   --> ...\vecdeque-rustsrc\library\alloc\src\collections\vec_deque\mod.rs:213:18
    |
213 |         unsafe { ptr::read(self.ptr().add(off.as_index())) }
...
help: alloc215 was allocated here:
  --> src\bin\v15_vecdeque_exhausted_into_iter_oob.rs:18:18
...
    = note: stack backtrace:
            0: std::collections::VecDeque::<u32>::buffer_read
                at ...\alloc\src\collections\vec_deque\mod.rs:213:18
            1: std::collections::VecDeque::<u32>::pop_front
                at ...\alloc\src\collections\vec_deque\mod.rs:2251:22
            2: main
                at src\bin\v15_vecdeque_exhausted_into_iter_oob.rs:29:13
```

Номера строк в логе относятся к patched-дереву `vecdeque-rustsrc`
(nightly-файл с двумя заменёнными функциями), а не к оригинальному
stable-файлу.

## Почему это не оригинальный результат

Issue #162452 и исправляющий PR #162462 существовали до нашего аудита
(2026-09-08), а в текущем nightly 1.102 исправление уже присутствует.
Наш вклад — воспроизведение на stable 1.99.0, нативный crash-пробник и
подтверждение OOB-чтения под Miri с custom sysroot; выдавать это за новую
находку нельзя.
