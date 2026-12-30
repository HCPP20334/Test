# Аудит stable-API 1.90–1.99 (`rust-src` 1.99.0)

## Как собирались данные

- `scripts/scan_stable.py` — грубый поиск публичных элементов с
  `#[stable(..., since = "1.9x.0")]` в `core`/`alloc`/`std`; результат:
  `stable_19x.json` (332 записи), вывод `scan_out.utf8.txt`.
- `scripts/scan_stable2.py` — поиск безопасных функций с `unsafe` в теле
  (после грубого удаления комментариев/строк); результат:
  `stable_19x_unsafe.json` (56 записей), вывод `scan2_out.utf8.txt`.
- `scripts/scan_regressions.py` и `scripts/filtered_diff.py` — сравнение
  `rust-src` stable 1.99 и nightly 1.102; сводка в
  `diff_summary.utf8.txt` (497 изменённых файлов), отфильтрованные
  soundness-совпадения — `regressions.utf8.txt`.
- `trustedlen.txt` — список реализаций `TrustedLen` в stable `library`
  (использовался при проверке гипотезы об итераторах/размерах).

Скрипты — архивные, содержат абсолютные пути автора к
`C:\Users\Администратор\.rustup\...` и требуют адаптации при запуске на другой
машине.

**Ограничение:** регулярные выражения не видят `unsafe` в helper'ах,
старых API, макросах и нестабильных модулях; 332 записи — не полный список
новых API, а эвристическая выборка. Отсутствие находки в таблице ниже не
является доказательством безопасности.

## Глубоко/средне проверенные кандидаты

Пути к исходникам указаны относительно
`...\toolchains\stable-x86_64-pc-windows-msvc\lib\rustlib\src\rust\library\`.

| Кандидат | Версия | Исходник (stable 1.99) | Что проверено | Вывод |
|---|---|---|---|---|
| `NumBuffer<T>` / `format_into` | 1.98 | `core\src\fmt\num.rs:276,320,764,796`; `core\src\fmt\num_buffer.rs:59` | размеры буферов: `MAX.ilog10()+1`, для знаковых `+2`; `diff = buf.len() - U128_MAX_DEC_N`; запись с конца | ошибок не видно |
| `LazyCell::force_mut`, `get`, `get_mut` | 1.94 | `core\src\cell\lazy.rs:179,277,301` | `PoisonOnPanic` guard (`lazy.rs:185-208`), состояния `OnceExclusiveState` | ошибок не видно |
| `LazyLock::force_mut`, `get_mut`, `get` | 1.94 | `std\src\sync\lazy_lock.rs:177,283,311` | poison-on-panic guard, переходы состояний | ошибок не видно |
| `VecDeque::retain_back` | 1.99 | `alloc\src\collections\vec_deque\mod.rs:1489` | обе ветки: `len > back.len()` и `len <= back.len()`; `Dropper`; `WrappedIndex::add`; `to_wrapped_index(self.len - len)`; порядок drop | статически корректно; Miri-стресс с паникующим `Drop` не проводился |
| `BTreeMap::extract_if` / `retain` | 1.91 | `alloc\src\collections\btree\map.rs:1192,1624`; `extract_if_inner` в `map.rs:1634` | `cur_leaf_edge.take()?` до `end_bound()`/предиката; при панике `cur_leaf_edge = None`, `dormant_root` восстанавливается в `Drop` | статически корректно; Miri-стресс с паникующим компаратором не проводился |
| `MaybeUninit::write_clone_of_slice` | 1.93 | `core\src\mem\maybe_uninit.rs:1223` | `Guard` с `initialized`, `forget(guard)` перед `assume_init_mut()` | корректно |
| `String::from_utf8_lossy_owned`, `FromUtf8Error::into_utf8_lossy` | 1.99 | `alloc\src\string.rs:691,2283` | преобразование `Vec<u8>`/ошибки UTF-8, `align_to`/`as_chunks` | ошибок не видно |
| `String::from_utf16le/be[_lossy]` | 1.98 | `alloc\src\string.rs:789,827,862,900` | `align_to::<u16>()` + `as_chunks::<2>()`, нечётный хвост | ошибок не видно |
| `Vec::push_mut`, `insert_mut` | 1.95 | `alloc\src\vec\mod.rs:1027,2333` | возврат `&mut` на новый элемент, выравнивание/инвалидация ссылок | ошибок не видно |
| `VecDeque::push_front_mut`, `push_back_mut`, `insert_mut` | 1.95 | `alloc\src\collections\vec_deque\mod.rs:2313,2356,2563` | кольцевые индексы, возврат `&mut` | ошибок не видно |
| `LinkedList::push_front_mut`, `push_back_mut` | 1.95 | `alloc\src\collections\linked_list.rs:868,939` | указатели на узлы, возврат `&mut` | ошибок не видно |
| `BTreeMap::append`, `bulk_push`, `Root`, `IntoIter`, `DropGuard`, `merge_iter` | — | `alloc\src\collections\btree\append.rs`, `map.rs`, `node.rs`, `merge_iter.rs` | беглый просмотр инвариантов дерева и drop-порядка | явного бага не замечено; полноценного стресс-теста не было |

## Остальные записи из 56 (`stable_19x_unsafe.json`)

Просмотрены поверхностно, очевидных проблем не найдено, исчерпывающей
проверки нет:

- `Cell::as_array_of_cells` (1.91);
- `Duration::from_nanos_u128` (1.93);
- `Layout::repeat`, `repeat_packed`, `extend_packed` (1.95);
- `array::repeat` (1.91);
- `MaybeUninit::write_copy_of_slice` (1.93);
- `Location::file_as_c_str` (1.92);
- `slice::as_array`, `as_mut_array` (1.93);
- `str::floor_char_boundary` (1.91);
- atomic `from_mut`, `get_mut_slice`, `from_mut_slice` для `bool`/указателей/целых
  (1.98), `AtomicPtr::fetch_byte_add/sub`, `fetch_or/and/xor` (1.91);
- `Box::new_zeroed_slice` (1.92), `Rc::new_zeroed*` (1.92),
  `Arc::new_zeroed*` (1.92);
- `Box::into_non_null`, `Vec::into_parts` (1.99);
- `BTreeMap::Entry::insert_entry` (1.92);
- `RwLockReadGuard::downgrade` (1.92).

## Stable ↔ nightly diff

В `regressions.utf8.txt` и `diff_summary.utf8.txt` зафиксировано сравнение
библиотек stable 1.99 и nightly 1.102. Среди изменений, похожих на
исправление soundness, найдено:

- `alloc/src/collections/btree/split.rs` — `DropGuard` с
  `intrinsics::abort_immediate()` для #158165;
- `alloc/src/collections/btree/map/tests.rs` — regression test для #158165;
- остальное — документация, `dangling`/`BoxRaw`/`RawVec` правки, новые
  нестабильные API и т.п.

Первичный автоматический фильтр не поймал ещё одно исправление памяти,
найденное позже при ручном разборе diff:

- `alloc/src/vec/into_iter.rs` — `into_vecdeque`: добавлено
  `|| this.len() == 0` (нормализация пустого диапазона в `0..0`);
- `alloc/src/collections/vec_deque/mod.rs` — новый precondition и
  `debug_assert` в `from_contiguous_raw_parts_in` (`initialized.start <
  capacity`, кроме `0 == 0`).

Это исправление
[rust-lang/rust#162452](https://github.com/rust-lang/rust/issues/162452)
(PR [#162462](https://github.com/rust-lang/rust/pull/162462), milestone
`1.100.0`): в stable 1.99 сборка `VecDeque` из исчерпанного `vec::IntoIter`
даёт `head == capacity` и OOB-чтение в `pop_front`. Воспроизведение и
логи: `../vecdeque_into_iter/README.md`, `repros/15_*`. Результат не
оригинальный — баг уже был известен upstream.

Других исправлений памяти, которые можно было бы принять за новый кандидат,
в просмотренном diff не обнаружено; это не доказывает их отсутствия.
