# Rust borrowck soundness: use-after-free через индекс массива

> **Актуальный статус проекта (30.12.2026):** этот отчёт описывает только
> первый этап (12 вариантов #160525). Дальнейшие этапы — `v13`
> (stale `mem::replace`, тот же корень #160525), `v14` (two-phase borrow,
> #166316/#160598), эксперименты с `BTreeMap::split_off` (#158165), аудит
> stable-API 1.90–1.99 и let-chain пробники, `v15` (`VecDeque` из
> исчерпанного `vec::IntoIter`, #162452), `v16`/`v17` (match guards:
> #161578 open и #160599 fixed) — задокументированы в
> [`WORKLOG.md`](WORKLOG.md), а исходники/логи аудита — в [`audit/`](audit/).
> Собственный новый UAF пока не найден; все подтверждённые баги памяти на
> данный момент совпадают с известными upstream-механизмами.

## Статус

Это **уже известная ошибка** rustc: [rust-lang/rust#160525](https://github.com/rust-lang/rust/issues/160525)  
«ConstantIndex and Index not flagged as potential aliases» (открыт 4 августа 2026).

PR с исправлением: [rust-lang/rust#160780](https://github.com/rust-lang/rust/pull/160780) — на 28.12.2026 ещё **не смержен**.

Новый issue открывать не нужно — это дубликат. Дополнительные варианты можно добавить комментарием к #160525 или тестами к PR #160780.

## Окружение проверки

- `rustc 1.99.0 (b940084d7 2026-09-28)` — все 12 примеров компилируются
- `rustc 1.102.0-nightly (995a63205 2026-12-14)` — все 12 примеров компилируются
- `miri 0.1.0 (995a63205e 2026-12-14)`
- Windows `x86_64-pc-windows-msvc`

Во всех примерах стоит `#![forbid(unsafe_code)]`.

## Исходный пример (issue #160525)

```rust
#![forbid(unsafe_code)]

fn main() {
    let mut arr = [[Box::new(42)]];
    let alias = &mut arr[0][{ let [row] = arr; drop(row); 0 }];
    println!("{}", **alias);
}
```

Miri:

```text
error: Undefined Behavior: constructing invalid value of type std::boxed::Box<i32>: encountered a dangling box (use-after-free)
 --> src/main.rs:4:20
  |
4 |     println!("{}", **alias);
  |                    ^^^^^^^ Undefined Behavior occurred here
```

## Найденные варианты

Все компилируются и все дают UB под Miri (`dangling box (use-after-free)`):

| # | Файл | Что меняется |
|---|------|--------------|
| 1 | `repros/01_baseline_mut.rs` | исходный пример с `&mut` |
| 2 | `repros/02_shared_ref.rs` | общая ссылка `&arr[0][...]` вместо `&mut` |
| 3 | `repros/03_no_explicit_drop.rs` | без `drop(row)`: `row` умирает в конце блока индекса |
| 4 | `repros/04_method_call.rs` | метод `.clone()` прямо на мёртвом месте, без переменной `alias` |
| 5 | `repros/05_struct_field.rs` | индексируется поле структуры `w.a[0][...]` |
| 6 | `repros/06_triple_nested.rs` | три уровня вложенности массива |
| 7 | `repros/07_second_row.rs` | `let [_, row] = arr;` перемещает вторую строку, индекс равен `1` |
| 8 | `repros/08_field_after_index.rs` | заимствуется поле `.v` умершего элемента |
| 9 | `repros/09_if_let.rs` | перемещение внутри `if let` в выражении индекса |
| 10 | `repros/10_wrapper_pattern.rs` | перемещение через вложенный шаблон структуры |
| 11 | `repros/11_deref_shared.rs` | общая перезаимствованная ссылка через `&*` |
| 12 | `repros/12_format_debug.rs` | мёртвое место передаётся прямо в `println!("{:?}", ...)` |

## Что ещё проверялось

- `Vec`: индексация и `pop/remove/clear` в выражении индекса — **отклоняются** borrowck.
- Метод-получатель с перемещением аргумента, `into_iter`, замыкания — **отклоняются**.
- `std::mem::replace(&mut arr[0], ...)` и `std::mem::take(&mut arr[0])` внутри индекса компилируются, но под Miri **UB не дают**: в слоте остаётся валидный `Box`, алиас читает его (`0`).
- Перемещение одного ряда при индексации другого (живого) ряда компилируется без UB (`42`).
- Всего прогнано 42 компилируемых варианта: 37 дали UB под Miri, 5 — нет (замены слота и чтение живого ряда).

## Причина

По гипотезе из #160525: после частичного перемещения `arr` через `ConstantIndex` последующее использование `arr[Index(_)]` не помечается borrowck как использование частично перемещённого значения. `check_if_path_or_subpath_is_moved` считает `ConstantIndex` и runtime `Index` независимыми проекциями.

## Как воспроизвести

```powershell
cd D:\Test\soundness-lab
python verify_miri.py
```

Скрипт запускает `cargo +nightly miri run --bin v<case>` для каждого `repros/*.rs` и складывает вывод в `miri-results/`.
