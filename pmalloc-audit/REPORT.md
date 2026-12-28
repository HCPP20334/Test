# Аудит `pmalloc` v0.9 (Windows header) — отчёт

Рабочая копия аудита: `D:\pmalloc-audit` (оригинал `D:\projects\C++\pmalloc` не изменялся).
Целевой заголовок: `cpp/bench/pmalloc_win.hpp`; зеркало `cpp/bench/srcs/pmalloc_win.hpp` синхронизировано.
Компилятор: `g++ 16.2.0` (w64devkit mingw-w64), `-std=c++20 -O2 -pthread` (MSVC/clang в окружении недоступны).
SHA256 исправленного заголовка: `17A156B4EC1CD8624002AA79833DC491E2801D127B568D164F0657AC98A3042A`.

## Состав папки `pmalloc-audit`
- `REPORT.md` — этот отчёт.
- `cpp/bench/pmalloc_win.hpp` — исправленный заголовок v0.9.
- `cpp/bench/pmalloc_win.fixes.patch` — патч `pmalloc_win.hpp` (оригинал → фикс), применяется из `cpp/bench` командой `git apply -p1 pmalloc_win.fixes.patch`.
- `cpp/bench/ptype_ex.cpp` — существующий functional/crash-набор, расширен регрессиями (`reference` после `pop_back`, OOB).
- `cpp/bench/pptr_test.cpp`, `cpp/bench/bench_cmp.cpp` — существующие тесты/бенчмарк (для самодостаточного запуска).
- `cpp/bench/audit/` — `audit_test.cpp`, `fallback_test.cpp`, `run_audit.ps1`, `lit_cases/`, `orig_repro.cpp`, `lit_probe*.cpp`, `static_init_*.cpp`, `bench_orig_wrap.cpp`.
- `original/` — снимок оригинальных `pmalloc_win.hpp` и `bench_cmp.cpp` для воспроизведения багов и сравнения бенчмарков (`orig_repro.cpp`, `lit_probe_orig.cpp`, `bench_orig_wrap.cpp` включают их относительно).

## Подтверждённые баги (воспроизведены на оригинале, затем исправлены)

### 1. Перевыровненные `T` в `pm_new<T>` и `pptr::ptr<T>`
- Причина: использовался `pm_malloc(sizeof(T))` вместо `pm_malloc_aligned(..., alignof(T))`.
- Было: `audit_test.exe overaligned_api` → 6 ошибок (`...80 % 256 = 128`, `...80 % 32768 = 128`) для `Over256/Over1024/Over32768`; placement-new по невыровненному адресу — UB.
- Исправление: `pm_new` → `pm_malloc_aligned(sizeof(T), alignof(T))` + очистка при исключении конструктора; `pptr::ptr<T>` → `malloc_mem_aligned(alloc_size, alignof(T))` (добавлен макрос `malloc_mem_aligned`).
- Стало: `audit_test.exe overaligned_api` → OK.

### 2. `vec_t::pop_back()` не инвалидирует `reference()`
- Причина: `pop_back()` не увеличивал `m_gen`, хотя документация обещает UAF при уменьшении (`shrank`).
- Было: `vec_ref_revive`: `push(1); r=reference(0); pop_back(); push(42); r.get()` → возвращает `42`, exit 2.
- Исправление: `++m_gen` в `pop_back()`; дополнительно `reference(i)` теперь проверяет `i < m_len` сразу (в `ref::get()` проверка уже была).
- Стало: `vec_ref_revive` → `ptype::vec_t: UAF detected`, abort exit 3; новые краш-кейсы `ptype_ex.cpp` (`uaf_pop_back`, `uaf_pop_back_push`, `oob_reference`) проходят; в `--func` добавлены проверки `valid(r)`.

### 3. Переполнение пользовательских литералов (`_i8`…`_u64`)
- Причина: `parse_digits` накапливал значение в `unsigned long long` по модулю 2^64, проверки диапазона не срабатывали; у `_u64` проверки не было вовсе.
- Было: `lit_probe_orig.cpp` компилируется (rc=0): `18446744073709551616_u64 == 0`, `18446744073709551621_i32 == 5`, `18446744073709551626_i8 == 10`.
- Исправление: `parse_digits`/`parse_decimal` возвращают `{value, overflow}` с проверкой до умножения/сложения; `static_assert(!overflow, ...)` во всех 8 операторах.
- Стало: все 4 файла `audit/lit_cases/*.cpp` отклоняются компилятором; `literals_ok` (граничные max-значения) проходит.

### 4. `pm_malloc_aligned`: принимались `alignment == 0` и не-степени-двойки `<= 16`
- Причина: проверка степени двойки стояла после раннего выхода `if (alignment <= kAlign) return pm_malloc(size);`.
- Было: `orig_repro.exe align`: `alignment=0 → NON-NULL`, `alignment=12 → NON-NULL` (в POSIX-версии проверка есть).
- Исправление: проверка `alignment == 0 || (alignment & (alignment - 1)) != 0 → nullptr` первой строкой.
- Стало: `audit_test.exe aligned_contract` → OK (0, 3, 12, 48, 1000 → nullptr; 1 → 16-выровненный блок).

### 5. Утечка памяти в `pm_new<T>`, если конструктор `T` бросает исключение
- Было: `orig_repro.exe pm_new_throw` → `live_blocks 0→1 (leak=1)`.
- Исправление: `try { placement new } catch (...) { pm_free(raw); throw; }`.
- Стало: `audit_test.exe pm_new_throw` → OK (включая over-aligned `pm_new<OverThrow>` — OS-память не утекает).

### 6. Исключения в `vec_t` (terminate и утечки)
- Причина: `relocate`, `reserve`, `grow_for_one`, `erase`, move-ctor/assign были `noexcept`; при бросающем move-конструкторе/присваивании — `std::terminate`; copy-ctor и initializer_list-ctor не чистили частично созданные элементы и heap-буфер; в initializer_list стоял `m_len++` до успешной конструкции.
- Было (`orig_repro.exe`):
  - `reserve_throw`, `move_ctor_throw`, `erase_throw` → аварийное завершение `0xC000001D` (trap от `std::terminate`);
  - `copy_throw` → `live_objects=45` (5 лишних копий), heap-блок утёк;
  - `initlist_throw` → `live_objects=5`, heap-блок утёк.
- Исправление:
  - `relocate` не `noexcept`: при бросающем move и наличии copy использует копирование (strong guarantee для `reserve`), чистит уже созданные элементы dst и пробрасывает; источники живы;
  - `reserve`/`grow_for_one` не `noexcept`, освобождают новый буфер при исключении;
  - copy-ctor и initializer_list-ctor чистят созданные элементы и буфер;
  - `m_len` увеличивается только после успешной конструкции;
  - `erase`, move-ctor, move-assign получили условный `noexcept` (`kTrivial || is_nothrow_...`).
- Стало: `audit_test.exe vec_exceptions` → OK (5 сценариев: copy-ctor, initializer_list, reserve, move-ctor из inline/SBO, erase).

### 7. Множественное определение TLS-init символов при включении заголовка в 2+ TU (MinGW g++)
- Причина: `inline thread_local` с динамической инициализацией/нетривиальным деструктором (`tls_thread_id = get_thread_id()`, `tls_free`, `tls_garb`) порождает в каждом TU `TLS init function for ...` без COMDAT → ошибка линковки.
- Было: линковка `static_init_b.cpp + static_init_main.cpp` → `multiple definition of 'TLS init function for pmalloc::pptr::tls_garb'` (также `tls_free`, `tls_thread_id`).
- Исправление: `tls_thread_id` убран (используется `get_thread_id()`); `tls_free_cache()` и `tls_garb()` — function-local `static thread_local` в inline-функциях.
- Стало: `audit_test.exe static_init` линкуется и печатает `static_init: ok=1`.

## Ложные тревоги / не баги
- `pm_realloc` на aligned-large блоках: `pm_usable_size` корректен (`seg + total_bytes - p = total - offset`), `alloc_sweep` (все размеры/выравнивания/realloc/calloc) проходит.
- `checked_mul` fallback (MSVC-ветка): в оригинале уже корректно `b < mx / a`; ветка проверена исчерпывающе (`fallback_test.cpp` с `-DPM_CHECKED_FALLBACK`, int8/uint8 полный перебор, остальные типы — сэмплы+random) → `fallback_checked: OK`. Для тестируемости добавлен макрос `PM_CHECKED_FALLBACK`.
- `fib/pmalloc_test.cpp` (v0.8) с заголовком v0.9 падает на `leak_probe(1)` из-за изменившегося учёта арены (1MB commit, `kPoolKeepOnCollect=8`) — устаревший тест, не баг v0.9.
- `pptr::handle::valid()/get()/operator->` — TOCTOU относительно одновременного `del()` из другого потока: по документации для этого нужен `pin_guard`, `get()` — сырой указатель. Не менял API; см. ограничения.

## Ограничения и рекомендации
- `pptr`: многопоточный доступ к объекту — только через `pin_guard`; `handle::get()`/`operator->` не пиннят. `del(h, is_nullptr_set=1)` изменяет сам handle — шарить handle без синхронизации нельзя. `pin_guard`-обёртка для `operator->` возможна, но добавит seq_cst pin на каждое обращение.
- `pm_malloc_aligned`: `alignment >= 65536` возвращает `nullptr` (`offset >= kSegmentSize`) — стоит задокументировать.
- Пробы `ptype_ex --crash` (4 GAP): `uaf_destroy` (ref переживает vec), `raw_ref_dangling` (сырой `int&` после роста), `double_free` (`pm_free` дважды — алиасинг блоков), `free_foreign` (указатель со стека → аппаратный AV). Не исправлялись (ценой производительности/регистрации блоков); для безопасности использовать `pptr`/`vec::reference`.
- `cpp/bench/pmalloc_posix.hpp` содержит тот же паттерн `inline thread_local` с нетривиальным TLS init/dtor — вероятно, аналогичная проблема multi-TU под GCC; вне рамок аудита (не проверял/не менял).
- `cpp/bench/srcs/strfast/*`, `cpp/bench/fib/*`, `test/jrsonnet/*` не трогались.

## Сводки прогонов
- `ptype_ex_gpp.exe --func` → `94 checks, 0 failed` (было 91 + 3 новые проверки `vec::reference`).
- `ptype_ex_gpp.exe --crash` → `required: 50 passed, 0 failed | probes: 4 caught, 4 gaps | skipped: 0` (добавлены `oob_reference`, `uaf_pop_back`, `uaf_pop_back_push`).
- `bench_pm.exe --check` → `CHECK pmalloc integrity=ok cross-thread=ok`.
- `audit_test.exe`: `alloc_sweep`, `aligned_contract`, `overaligned_api`, `nontrivial_vec`, `pm_new_throw`, `vec_exceptions`, `literals_ok`, `stress_raw_threads`, `stress_pptr_threads`, `stress_pptr_churn`, `pptr_handle_race` → OK; `vec_ref_revive` → UAF abort (exit 3).

## Тесты
- `powershell -NoProfile -ExecutionPolicy Bypass -File audit\run_audit.ps1` (из `cpp/bench`) → `ALL AUDIT TESTS PASSED` (exit 0): `audit_test` (все режимы), `vec_ref_revive` (UAF abort), `fallback_test`, 4 compile-fail литерала, `static_init` (2 TU), `ptype_ex --func/--crash`, `bench_cmp --check`.
- `g++ -std=c++20 -O2 -pthread pptr_test.cpp -o audit\pptr_test_gpp.exe` затем `audit\pptr_test_gpp.exe 0/1/2`: mode 0 UAF abort (exit 3); mode 1 double del → `Warn! ... Double Free`, false, exit 0; mode 2 dangling after slot reuse → UAF abort (exit 3).
- `orig_repro.cpp` — репро на оригинальном заголовке (`original/pmalloc_win.hpp`): `align`, `pm_new_throw`, `copy_throw`, `initlist_throw`, `reserve_throw`, `move_ctor_throw`, `erase_throw`; `lit_probe_orig.cpp` — переполнение литералов на оригинале (компилируется, rc=0); `lit_probe.cpp` — негативный compile-probe к исправленному заголовку (должен не компилироваться).
- `bench_orig_wrap.cpp` — сборка оригинального `bench_cmp.cpp` со снимком оригинального заголовка для сравнения бенчмарков.
- Синтаксис-проверка `test.cpp`, `ptype.cpp`, `obfs.cpp`, `pptr_bench_console.cpp`, `fib/pmalloc_test.cpp` — rc=0.
- Сборка/запуск из папки репы: `cd cpp/bench` затем `g++ -std=c++20 -O2 -pthread audit\orig_repro.cpp -o audit\orig_repro.exe` (и аналогично остальные); `run_audit.ps1` сам переходит в `cpp/bench`.

## Бенчмарки (оригинал vs исправленный заголовок)
`audit\bench_orig.exe` (обёртка над оригинальным `bench_cmp.cpp`/заголовком) vs `audit\bench_pm.exe`, `--reps 5 --threads 4`, свой процесс на сценарий; мед. время, мс (MOPS):

| сценарий | оригинал | исправленный |
|---|---|---|
| pairs32 | 30.23 ms (661.6 Mops) | 30.08 ms (665.0 Mops) |
| mixed_small | 98.73 ms (101.3 Mops) | 99.99 ms (100.0 Mops) |
| mt_mixed | 73.06 ms (328.5 Mops) | 69.91 ms (343.3 Mops) |
| xfree_batch | 24.72 ms (323.6 Mops) | 24.55 ms (325.8 Mops) |
| large1m_full | 9.22 ms (1.1 Mops) | 9.13 ms (1.1 Mops) |

Разница в пределах шума; правки в горячем пути аллокатора не затронуты (изменения касаются валидации alignment в `pm_malloc_aligned`, over-aligned путей `pm_new`/`pptr::ptr`, `vec_t` и литералов; для `pptr::ptr<T>` с `alignof<=16` добавляется только проверка степени двойки в `pm_malloc_aligned`).
