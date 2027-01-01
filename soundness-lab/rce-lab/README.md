# rce-lab — безопасный Rust, UAF → arbitrary R/W → RCE (`system("calc.exe")` / `system("id")`)

PoC-эксплуатация soundness-бага borrowck из `repros/13_stale_replace_overlap.rs`
([rust-lang/rust#160525](https://github.com/rust-lang/rust/issues/160525)).
В обоих вариантах стоит `#![forbid(unsafe_code)]`, нет FFI и зависимостей:
вызов `system` происходит через повреждённую vtable.

- `src/main.rs` → bin `rce-lab`: Windows x64, `ucrtbase!system("calc.exe")`.
- `src/main_linux.rs` → bin `main_linux`: Linux x86_64, `glibc!system("id")`.

Окружение проверки:

- Windows 10 IoT Enterprise LTSC 10.0.19044 (x64),
  `rustc 1.99.0 (b940084d7 2026-09-28)`, debug и release;
- WSL2 Debian 13 (trixie), glibc 2.41,
  `rustc 1.99.0 (b940084d7 2026-09-28)` (`x86_64-unknown-linux-gnu`),
  debug и release.

`Cargo.toml` объявляет два бинарника (`rce-lab` и `main_linux`) и
`default-run = "rce-lab"`.

## Windows: сборка и запуск

```powershell
cd D:\Test\soundness-lab\rce-lab
cargo build --release --bin rce-lab
.\target\release\rce-lab.exe
```

Также работает `cargo run --release` (запускает `rce-lab` по умолчанию).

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

## Linux: сборка и запуск

Сборка проверялась в WSL2 Debian 13 с нативным
`rustc 1.99.0 (x86_64-unknown-linux-gnu)`. Явный `--target` кладёт артефакты
в `target/x86_64-unknown-linux-gnu/`, не смешивая их с Windows-сборкой в
`target/release/`.

```sh
cd /mnt/d/Test/soundness-lab/rce-lab
cargo build --release --bin main_linux --target x86_64-unknown-linux-gnu
./target/x86_64-unknown-linux-gnu/release/main_linux
```

Ожидаемый вывод (адреса ASLR каждый раз разные; вывод `id` — от дочернего
`/bin/sh -c id`, запущенного через `system`):

```text
[+] exe base:  0x5f5414ce1000
[+] imports:   687 dynamic relocations
[+] system:    0x70fca7b47090 (module 0x70fca7af4000)
[+] modules:   [70fca7af4000]
[+] vtable:    0x5f5414d34cb8 (method slot = 0x5f5414cf8720)
uid=1000(dev) gid=1000(dev) groups=1000(dev),4(adm),24(cdrom),27(sudo),30(dip),46(plugdev),100(users),103(docker)
[+] system("id") returned 0
```

Release-бинарник прогнан 3 раза подряд, debug — 1 раз; во всех запусках
`system("id")` вернул 0.

## Цепочка (Windows)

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

## Цепочка (Linux, `src/main_linux.rs`)

Шаги 1 и 4–5 те же, отличия в аллокаторе и разборе загруженных модулей:

1. **UAF из #160525** — тот же `mem::replace` через мёртвый слот массива.

2. **Overlap в glibc malloc.** Освобождённый 8-байтный `Box<u64>` попадает в
   tcache-бин размера `0x20`. Следующий `Box::new(inner)` (внешний
   `Box<Box<u64>>`, тоже запрос 8 байт) получает этот же чанк по LIFO, поэтому
   `old` перекрывает поле-указатель `victim`.

3. **Резолв `system` через ELF.** Без FFI и без чтения `/proc/self/maps`:
   - база exe ищется сканированием 4-КиБ страниц вниз от `anchor` до
     сигнатуры `\x7fELF`;
   - из `PT_DYNAMIC` читаются `DT_STRTAB`, `DT_SYMTAB`, `DT_RELA`, `DT_JMPREL`,
     `DT_HASH`/`DT_GNU_HASH`;
   - перебираются релокации `R_X86_64_64`, `R_X86_64_GLOB_DAT`,
     `R_X86_64_JUMP_SLOT` для символов `STT_FUNC`/`STT_GNU_IFUNC`; значение
     разрешённого GOT-слота указывает в загруженный модуль (libc), его база
     находится тем же сканированием страниц вниз до `\x7fELF`;
   - по динамическим символам модуля (число символов вычисляется из
     `DT_GNU_HASH` или `DT_HASH`) ищется определённый экспорт `system`.

   В проверенном запуске найдена libc с базой `0x70fca7af4000` и
   `system = 0x70fca7b47090`.

4. **Hijack vtable.** `data` → `"id\0"`, `vtable` → `fake_vtable` со слотом
   `[3] = system`. В SysV x86_64 ABI получатель `&self` передаётся в `RDI`,
   поэтому динамический вызов `run(&self) -> i32` вызывает
   `system(const char *cmd) -> int` с `RDI = "id"`.

## Ограничения и замечания

- Это **UB**, Miri пометит программу так же, как `v13`. Эксплуатация Windows
  работает благодаря конкретному поведению аллокатора и PE на Windows x64
  (10.0.19044): переиспользованию 8-байтного чанка в 16-байтном bucket NT heap,
  формату PE, ABI `RCX`. Linux-вариант опирается на tcache glibc (0x20-бин,
  glibc ≥ 2.26), формат ELF64 и SysV ABI x86_64; на другой платформе или
  версии аллокатора цепочку нужно адаптировать. `main_linux.rs` не
  предназначается для запуска на Windows, а `main.rs` — на Linux.
- Баг относится к `rustc` 1.99.0 / 1.102.0-nightly; PR с исправлением —
  [rust-lang/rust#160780](https://github.com/rust-lang/rust/pull/160780).
  Это демонстрация последствий soundness-бага, а не обход гарантий Rust на
  исправном компиляторе.
- В `src/main.rs` и `src/main_linux.rs` нет `unsafe` и нет `extern`: `system`
  вызывается только через повреждённую таблицу виртуальных методов.
