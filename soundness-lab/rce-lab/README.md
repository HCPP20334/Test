# rce-lab — безопасный Rust, UAF → arbitrary R/W → RCE (`system("calc.exe")`)

PoC-эксплуатация soundness-бага borrowck из `repros/13_stale_replace_overlap.rs`
([rust-lang/rust#160525](https://github.com/rust-lang/rust/issues/160525)).
В коде стоит `#![forbid(unsafe_code)]`, нет FFI и зависимостей: вызов
`ucrtbase!system("calc.exe")` происходит через повреждённую vtable.

Окружение проверки: Windows 10 IoT Enterprise LTSC 10.0.19044 (x64),
`rustc 1.99.0 (b940084d7 2026-09-28)`, debug и release.

## Запуск

```powershell
cd D:\Test\soundness-lab\rce-lab
cargo run --release
```

Ожидаемый вывод (адреса ASLR каждый раз разные):

```text
[+] exe base:  0x7ff656aa0000
[+] imports:   82 entries from ["api-ms-win-core-synch-l1-2-0.dll", "KERNEL32.dll", "ntdll.dll", "VCRUNTIME140.dll", "api-ms-win-crt-string-l1-1-0.dll", "api-ms-win-crt-runtime-l1-1-0.dll", "api-ms-win-crt-math-l1-1-0.dll", "api-ms-win-crt-stdio-l1-1-0.dll", "api-ms-win-crt-locale-l1-1-0.dll", "api-ms-win-crt-heap-l1-1-0.dll"]
[+] system:    0x7ff9797ae5c0 (module 0x7ff979700000)
[+] modules:   [7ff97b870000, 7ff9792e0000, 7ff9799e0000, 7ff966e90000, 7ff979700000]
[+] vtable:    0x7ff656abb568 (method slot = 0x7ff656aa3600)
[+] system("calc.exe") returned 0
```

После запуска открывается Калькулятор (`CalculatorApp`), процесс завершается с
кодом 0. Повторный запуск тоже работает (системный `system` возвращает 0,
Калькулятор активируется/запускается).

## Цепочка

1. **UAF из #160525.** `arr` перемещается и освобождается прямо в выражении
   индекса, но borrowck считает `arr[0][..]` живым местом:

   ```rust
   let mut arr = [[Box::new(0x1111_1111_1111_1111u64)]];
   let alias = &mut arr[0][{ let [row] = arr; drop(row); 0 }];
   let old = mem::replace(alias, replacement);
   ```

   `drop(row)` освобождает 8-байтный `Box<u64>`, а `mem::replace` читает старый
   указатель из мёртвого слота в `old: Box<u64>` — это висячий `Box`.

2. **Overlap → arbitrary read/write.** Сразу после освобождения выделяется
   `victim: Box<Box<u64>> = Box::new(inner)`. Внешний `Box` — это 8-байтное
   выделение, Windows heap (`HeapAlloc`) отдаёт его из того же 16-байтного
   bucket, что и освобождённый чанк. Теперь `old` и поле-указатель `victim`
   лежат по одному адресу: запись `*old = addr` меняет внутренний указатель
   `victim`, а `**victim` читает/пишет `u64` по произвольному адресу `addr`.
   Примитив проверяется на стековой переменной (`marker`).

3. **Резолв `system` без FFI/PEB.** Через arbitrary read парсится PE:
   - база exe ищется сканированием 64-КиБ границ вниз от адреса функции
     `anchor` до сигнатуры `MZ`;
   - из таблицы импортов берутся адреса функций (IAT), по каждому находится
     база загруженного модуля;
   - в таблице экспортов модулей ищется `system` — находится в `ucrtbase.dll`
     (`0x7ff9797ae5c0` при базе `0x7ff979700000`).

   Адреса не захардкожены, ASLR обходится чтением памяти.

4. **Hijack vtable.** Локальная переменная `runner: Box<dyn Runner>` — это
   fat pointer `(data, vtable)` на стеке. Через arbitrary write:
   - `data` → указатель на `"calc.exe\0"` (`CString`);
   - `vtable` → буфер `fake_vtable: Vec<u64>`, где слот метода `[3]` заменён на
     `system` (layout одно-методного трейта: `[0]` drop, `[1]` size, `[2]`
     align, `[3]` `run`).

   Вызов `invoke(&mut runner)` (динамическая диспетчеризация, `#[inline(never)]`
   + `black_box`) передаёт `data` в `RCX` и прыгает на `system`:
   `system("calc.exe")`. Возврат `i32` из `system` возвращается из `run`.

5. **Без double free.** `mem::forget(runner)` и `mem::forget(arb)` — иначе
   испорченные указатели приведут к `STATUS_HEAP_CORRUPTION` при drop.

## Ограничения и замечания

- Это **UB**, Miri пометит программу так же, как `v13`. Эксплуатация работает
  благодаря конкретному поведению аллокатора и PE на Windows x64 (10.0.19044):
  переиспользованию 8-байтного чанка в 16-байтном bucket NT heap, формату PE,
  ABI `RCX`. На другой платформе/версии heap цепочку нужно адаптировать.
- Баг относится к `rustc` 1.99.0 / 1.102.0-nightly; PR с исправлением —
  [rust-lang/rust#160780](https://github.com/rust-lang/rust/pull/160780).
  Это демонстрация последствий soundness-бага, а не обход гарантий Rust на
  исправном компиляторе.
- В `src/main.rs` нет `unsafe` и нет `extern`: `system` вызывается только через
  повреждённую таблицу виртуальных методов.
