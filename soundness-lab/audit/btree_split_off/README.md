# `BTreeMap::split_off` + паника компаратора (известный #158165)

Здесь лежат исходники и логи экспериментов с `BTreeMap::split_off`, когда
`Ord::cmp` паникует в середине операции.

## Файлы

- `btree_split_drops.rs` — `BTreeMap<K, V>` с ключами/значениями,
  считающими свои `Drop` по `id`, и компаратором, паникующим на заданном
  номере сравнения. CLI: `size panic_at [key]`.
- `btree_split_panic.rs` — более простой вариант с `Box<i32>`-значениями.
- `btree_drop_panic.rs` — проверка обычной паники в `Drop` ключа/значения при
  уничтожении `BTreeMap` (размеры 1/12/89, точки 0/середина/последний).
- `miri-logs/` — логи Miri с custom sysroot, где `split.rs` stable-подобный
  (без ночного abort-guard). Логи сохранены в UTF-8.

## Нативные прогоны (stable 1.99.0)

`btree_split_drops.exe 100 2`:

```text
STATE err=true cmp=3 len=100
EXIT=-1073741795
```

`DOUBLE_KEY` / `DOUBLE_VAL` не печатались. Для `1000 8`:

```text
STATE err=true cmp=9 len=1000
EXIT=-1073741795
```

`btree_drop_panic.exe` (паника в `Drop` при уничтожении карты):

```text
size=1 point=0 key=true panicked=true bad=[]
size=1 point=0 key=false panicked=true bad=[]
...
size=12 point=11 key=true panicked=true bad=[]
size=12 point=11 key=false panicked=true bad=[]
...
size=89 point=88 key=true panicked=true bad=[]
size=89 point=88 key=false panicked=true bad=[]
```

То есть при обычной панике деструктора каждый ключ/значение был уничтожен
ровно один раз (`bad=[]`); чистого double-drop счётчиками не зафиксировано.

## Miri с custom sysroot

Miri напрямую использует stable std не может, поэтому в
`MIRI_LIB_SRC` подставлялся каталог `btree-rustsrc` с stable-подобным
`split.rs`/`map.rs` (без `DropGuard`/`abort_immediate`). Запуски:
`size=200, panic at 2`; `size=1000, panic at 2,3,5,6,8,10,11`.
Во всех случаях:

- `caught_err=true`, `map.len=1000`;
- затем паника в `deallocating_next_unchecked` и
  `error: abnormal termination: the program aborted execution` (exit=1).

Чистого Miri UAF/double-free получить не удалось; stock nightly Miri
аварийно завершается в `split.rs:64` из-за добавленного upstream guard.

## Почему это не оригинальный результат

В nightly 1.102 (и, по regression test, в исправлении upstream) в
`alloc/src/collections/btree/split.rs` добавлен `DropGuard`, который при
разворачивании вызывает `intrinsics::abort_immediate()`, а в
`alloc/src/collections/btree/map/tests.rs:2431` есть комментарий:

> Regression test for #158165: a comparator that panics partway through
> ... double free.

Следовательно, механизм уже известен как
[rust-lang/rust#158165](https://github.com/rust-lang/rust/issues/158165) и не
может выдаваться за собственный новый UAF.
