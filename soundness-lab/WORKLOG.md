# Журнал работ по поиску UAF в безопасном Rust

Этот файл фиксирует **всё, что было сделано** в рамках исследования, включая
тупиковые ветки, известные upstream-баги и честные ограничения проверок.
Исходники экспериментов и вспомогательные скрипты лежат в `audit/`.

## Окружение

- `rustc 1.99.0 (b940084d7 2026-09-28)` — stable;
- `rustc 1.102.0-nightly (995a63205 2026-12-14)` — nightly;
- `miri 0.1.0 (995a63205e 2026-12-14)`;
- Windows `x86_64-pc-windows-msvc`;
- исходники библиотек: `rust-src` для stable и nightly
  (`...\.rustup\toolchains\<toolchain>\lib\rustlib\src\rust\library`);
- исходников компилятора (`rustc_borrowck` и т.п.) на диске нет, поэтому
  borrowck-гипотезы проверялись чёрным ящиком: компиляция + Miri как оракул.

Основные требования к PoC: `#![forbid(unsafe_code)]`, желательно stable Rust и
подтверждение UB через Miri.

## Хронология

### 1. Индекс массива и частичное перемещение (известный #160525)

Первоначальный трек — `ConstantIndex` vs runtime `Index` в borrowck.
Было собрано 42 компилируемых варианта: 37 дали UB под Miri, 5 — нет
(`mem::replace`/`mem::take` в индексе и чтение живого ряда). В репозиторий
попали 12 минимальных PoC: `repros/01_*.rs` … `repros/12_*.rs`,
логи — `miri-results/01_*.txt` … `12_*.txt`.

Механизм: после частичного перемещения `arr` через `ConstantIndex`
использование `arr[Index(_)]` не считается borrowck использованием частично
перемещённого значения. Под Miri все 12 дают
`dangling box (use-after-free)`.

Статус: **известный upstream-баг
[rust-lang/rust#160525](https://github.com/rust-lang/rust/issues/160525)**,
не оригинальный результат. Старый отчёт — `REPORT.md`, черновик комментария —
`ISSUE_COMMENT.md`.

### 2. `v13_stale_replace_overlap.rs` — тот же корень #160525

Идея: получить `&mut` на элемент, который затем перемещается и уничтожается
в выражении индекса, после чего заменить слот через `std::mem::replace`.

```rust
let replacement = Box::new(7i32);
let mut arr = [[Box::new(42i32)]];
let alias = &mut arr[0][{ let [row] = arr; drop(row); 0 }];
let mut old = std::mem::replace(alias, replacement);
let other = Box::new(1000i32);
*old = 0x41414141;
```

`replace` читает «мёртвый» `Box`, затем новая аллокация переиспользует
освобождённый чанк, и запись через `old` меняет `other`. Miri фиксирует UB:
`encountered a dangling box (use-after-free)`.

Статус: подтверждённый UAF, но **не оригинальный** — тот же механизм #160525.
Исходник: `repros/13_stale_replace_overlap.rs`,
лог: `miri-results/13_stale_replace_overlap.txt`.

### 3. `v14_two_phase_borrow_uaf.rs` — известный two-phase borrow баг

Идея: дыра в liveness two-phase borrow в цикле позволяет одновременно иметь
`&mut` и общую ссылку на `Option<Box<i32>>`, затем освободить `Box`, пока
ссылка на него ещё используется.

Ключевой фрагмент:

```rust
let mut r: Option<&mut Box<i32>> = None;
'b: {
    r = Some(v.insert(match cond() {
        false => break 'b,
        true => Box::new(1337),
    }));
    // ...
}
let inner: &i32 = v.as_ref().unwrap();
drop(std::mem::replace(r.unwrap(), Box::new(9999)));
println!("inner = {}", *inner);
```

Miri фиксирует UB в `std::mem::replace(r.unwrap(), ...)`: попытка retag
`Unique` для тега, которого уже нет в borrow stack (Stacked Borrows).

Статус: подтверждённый UAF, но **не оригинальный** — связан с
rust-lang/rust#166316 и #160598. Исходник:
`repros/14_two_phase_borrow_uaf.rs`, лог:
`miri-results/14_two_phase_borrow_uaf.txt`.

### 4. Эксперименты с `mem::forget` для коллекций

В `miri-lab/src/bin/` добавлены безопасные эксперименты:

- `tmp_vec_drain_forget.rs` — `mem::forget` на `Vec::drain`;
- `tmp_deque_drain_forget.rs` — `mem::forget` на `VecDeque::drain`;
- `tmp_hash_drain_forget.rs` — `mem::forget` на `HashMap::drain`;
- `tmp_extract_if_forget.rs` — `mem::forget` на `Vec::extract_if`;
- `tmp_unpin_check.rs` — проверка `Unpin` у `ManuallyDrop<PhantomPinned>`.

Цель — проверить, не ломает ли забытый guard инварианты коллекции
(длину, границы, последующие push/чтение). Чистого UAF/двойного drop эти
эксперименты не дали.

Отдельно отмечено: `ManuallyDrop<PhantomPinned>` действительно реализует
`Unpin`, но безопасно достать `PhantomPinned` из `ManuallyDrop` нельзя —
`ManuallyDrop::take` является `unsafe fn`; в `tmp_unpin_check.rs` вызов без
`unsafe` не компилируется (файл с `#![forbid(unsafe_code)]`).

### 5. `BTreeMap::split_off` и паника компаратора (известный #158165)

Проверялась гипотеза о неконсистентном состоянии `BTreeMap` при панике
`Ord::cmp` внутри `split_off`.

Что сделано:

- разобрана реализация stable 1.99: `split_off` вызывает `search_node` внутри
  цикла после `move_suffix`; при панике компаратора `left_root`/`right_root`/
  `length` остаются некогерентными;
- в nightly 1.102 обнаружен `DropGuard` с `intrinsics::abort_immediate()`
  (`alloc/src/collections/btree/split.rs:64`) и regression test
  (`alloc/src/collections/btree/map/tests.rs:2431`, комментарий про #158165);
- написаны и прогнаны нативные тесты `btree_split_drops.rs`,
  `btree_split_panic.rs`, `btree_drop_panic.rs` (счётчики drop по id,
  паника компаратора/деструктора);
- собран custom sysroot с stable-подобным `split.rs` и прогнан Miri на
  размерах 200/1000 и разных номерах сравнения, где происходит паника.

Результаты:

- `btree_split_drops.exe 100 2`: `STATE err=true cmp=3 len=100`, процесс
  аварийно завершается с кодом `-1073741795`; `DOUBLE_KEY`/`DOUBLE_VAL` не
  печатались;
- `btree_split_drops.exe 1000 8`: `STATE err=true cmp=9 len=1000`, тот же
  аварийный код; явный double-free счётчиками не зафиксирован;
- `btree_drop_panic.exe`: паника в `Drop` ключа/значения при уничтожении
  `BTreeMap` (размеры 1/12/89, точки 0/середина/последний) — все `bad=[]`,
  каждый элемент уничтожен ровно один раз;
- Miri с custom sysroot (size=1000; panic на сравнениях 2,3,5,6,8,10,11):
  во всех случаях `caught_err=true`, `map.len=1000`, затем паника в
  `deallocating_next_unchecked` и `error: abnormal termination: the program
  aborted execution` (exit=1). Чистого Miri UAF/double-free получить не
  удалось; stock nightly Miri аварийно завершается в `split.rs:64`.

Статус: **реальный safe-механизм в stable 1.99, но уже известный upstream
баг rust-lang/rust#158165** (ночной abort-guard + regression test).
Оригинальным результатом не считается. Подробности и исходники:
`audit/btree_split_off/`.

### 6. Аудит новых stable-API 1.90–1.99 и сравнение stable ↔ nightly

Скриптами `scan_stable.py` / `scan_stable2.py` по `rust-src` stable собрана
инвентаризация публичных API с `since >= 1.90`: 332 записи, из них 56
безопасных функций с `unsafe` в теле (`stable_19x_unsafe.json`). Это
эвристика по регулярным выражениям, а не доказательство полноты: она не
ловит `unsafe` в вызываемых helper'ах, старых API и макросах.

Скрипты `filtered_diff.py` / `scan_regressions.py` сравнили `library` stable
1.99 и nightly 1.102: 497 изменённых файлов; фильтр по soundness-словам и
регрессиям не выявил других исправлений памяти, кроме #158165 и правок
документации/`dangling`-указателей.

Глубже просмотрены (исходники stable, вывод — «бага не найдено»):

- `core::fmt::NumBuffer` / `format_into` (1.98): размеры буферов
  `MAX.ilog10()+1` / `+2`, `diff = buf.len() - U128_MAX_DEC_N`, запись с конца
  — ошибок не видно;
- `LazyCell::force_mut/get` (1.94) и `LazyLock::force_mut/get_mut/get` (1.94):
  `PoisonOnPanic` / `OnceExclusiveState` — ошибок не видно;
- `VecDeque::retain_back` (1.99): обе ветки (`len > back.len()` и иначе),
  `WrappedIndex::add` (inherent unsafe fn), `to_wrapped_index(self.len - len)`,
  drop-порядок с `Dropper` — статически логика корректна; отдельный Miri-прогон
  с паникующим `Drop` и всеми вращениями кольца **не делался**;
- `MaybeUninit::write_clone_of_slice` (1.93): `Guard` с `initialized`,
  `forget(guard)`, затем `assume_init_mut()` — корректно;
- `String::from_utf8_lossy_owned`, `FromUtf8Error::into_utf8_lossy`,
  `from_utf16le/be[_lossy]` (1.98/1.99): `align_to::<u16>()` +
  `as_chunks::<2>()` — ошибок не видно;
- `Vec::push_mut/insert_mut`, `VecDeque::push_front_mut/push_back_mut/insert_mut`,
  `LinkedList::push_front_mut/push_back_mut` (1.95): код выглядит корректно;
- `BTreeMap::extract_if`/`retain` (1.91): `cur_leaf_edge.take()?` до
  `end_bound()`/предиката; при панике `cur_leaf_edge = None`, `dormant_root`
  восстанавливается в `Drop` — корректно (Miri-стресс с паникой компаратора
  не делался);
- поверхностно просмотрены `BTreeMap::append`, `bulk_push`, `Root`,
  `IntoIter`, `DropGuard`, `merge_iter.rs`: явного бага не замечено, но
  полноценного стресс-теста не было.

Остальные пункты из 56 (например, `Cell::as_array_of_cells`,
`Duration::from_nanos_u128`, `Layout::extend_packed/repeat`, `array::repeat`,
`write_copy_of_slice`, `file_as_c_str`, `slice::as_array/as_mut_array`,
`floor_char_boundary`, atomic `from_mut*`/`get_mut_slice`/`fetch_*`,
`new_zeroed*`, `Box::into_non_null`, `Vec::into_parts`,
`BTreeMap::insert_entry`, `RwLock::downgrade`) просмотрены поверхностно:
очевидных проблем не найдено, но и исчерпывающей проверки нет.

Подробная таблица и ссылки на строки исходников:
`audit/stable_19x/AUDIT.md`. Скрипты и данные:
`audit/stable_19x/scripts/`, `stable_19x.json`,
`stable_19x_unsafe.json`, `scan_out.utf8.txt`, `scan2_out.utf8.txt`,
`regressions.utf8.txt`, `diff_summary.utf8.txt`, `trustedlen.txt`.

### 7. Проверка let-chain / временных заимствований (probes lc01–lc06)

Через `probe.py` создан отдельный проект `probe2024` (edition 2024) под
nightly Miri. Проверялись идеи с `if let` цепочками и `RefCell`:

| Файл | Идея | Результат |
|------|------|-----------|
| `lc01_mutate.rs` | `if let Some(r) = v.as_mut() && { drop(v.take()); true }` | `E0499` — borrowck отклоняет |
| `lc02_two_lets.rs` | два `if let Some(...) = v.as_mut()` подряд | `E0499` — borrowck отклоняет |
| `lc03_refcell_guard.rs` | `RefCell::borrow_mut()` в let-chain и повторный `borrow_mut()` | runtime panic `RefCell already borrowed` |
| `lc04_refcell_shared.rs` | mutable + shared borrow через `RefCell` в let-chain | runtime panic `RefCell already mutably borrowed` |
| `lc05_while_chain.rs` | `while let` с `RefCell` и вложенным `borrow()` | runtime panic `RefCell already mutably borrowed` |
| `lc06_closure_mut.rs` | `RefCell` + метод, мутирующий через `borrow_mut()` | runtime panic `RefCell already borrowed` |

Ни один пробник не дал UB. Исходники и логи:
`audit/let_chain_probes/`.

## Что НЕ найдено / текущий статус

- Собственный **новый** UAF в безопасном Rust пока **не найден**.
- Есть два подтверждённых UAF (`v13`, `v14`), но оба сводятся к уже известным
  upstream-механизмам (#160525 и #166316/#160598) и отклонены как
  неоригинальные.
- `BTreeMap::split_off` (#158165) — реальный safe-баг в stable 1.99, но уже
  известен upstream (ночной abort-guard и regression test).
- Новые stable-API 1.9x и diff stable↔nightly не дали явного кандидата;
  часть кандидатов проверена только статически (в частности
  `VecDeque::retain_back`, `BTreeMap::extract_if`, `BTreeMap::append`
  требуют Miri-стресса с паникующими `Drop`/компараторами).
- Компиляторные borrowck-гипотезы (let-chain) либо отклонены borrowck, либо
  упираются в runtime-проверки `RefCell` и не дают UB.

## Возможные следующие шаги

1. Miri-стресс `VecDeque::retain_back` (паникующий `Drop`, все позиции
   `head`, оба направления) и `BTreeMap::extract_if`/`append` (паника
   компаратора, счётчики drop).
2. Продолжить поиск не-`#158165` ошибок panic-safety в `BTreeMap`, `BinaryHeap`,
   `sort`, `HashMap`/hashbrown, `String` под Miri.
3. Искать новые borrowck-дыры вне классов #160525/#166316/#164705/#164738/
   #165308: drop elaboration, async/generator state machines, match ergonomics,
   временные области видимости.
4. Любой кандидат оформлять как `repros/vNN_*.rs` + `miri-lab/src/bin/vNN_*.rs`,
   прогонять `python verify_miri.py` и сохранять лог в `miri-results/`.
5. Если кандидат окажется уже известным upstream — честно помечать и не
   выдавать за оригинал.
