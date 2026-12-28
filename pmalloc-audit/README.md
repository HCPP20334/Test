# pmalloc v0.9 audit (`pmalloc_win.hpp`)

Аудит аллокатора `pmalloc` и safe-API (`pptr`/`ptype`) + исправления и регрессионные тесты.

- Подробный отчёт: [`REPORT.md`](REPORT.md) — 7 подтверждённых багов (репро на оригинале → фикс → тест), ложные тревоги, ограничения, результаты тестов и бенчмарков.
- Исправленный заголовок: `cpp/bench/pmalloc_win.hpp`.
- Патч к оригиналу: `cpp/bench/pmalloc_win.fixes.patch` (`git apply -p1 pmalloc_win.fixes.patch` из `cpp/bench`).
- Снимок оригиналов для репро/сравнения: `original/`.

## Быстрый запуск

Нужен `g++` с C++20 (проверено на w64devkit GCC 16.2.0, Windows):

```powershell
cd cpp\bench
powershell -NoProfile -ExecutionPolicy Bypass -File audit\run_audit.ps1
```

Скрипт собирает и запускает `audit/audit_test.cpp` (alloc_sweep, overaligned_api, vec_exceptions, литералы, 3 стресс-теста и др.), `vec_ref_revive` (ожидается UAF abort), `fallback_test.cpp` с `-DPM_CHECKED_FALLBACK`, compile-fail кейсы литералов, `static_init` (2 TU), `ptype_ex.cpp --func/--crash` и `bench_cmp.cpp --check`.

Отдельные репро на оригинальном заголовке:

```powershell
cd cpp\bench
g++ -std=c++20 -O2 -pthread audit\orig_repro.cpp -o audit\orig_repro.exe
.\audit\orig_repro.exe pm_new_throw   # и align, copy_throw, initlist_throw, reserve_throw, move_ctor_throw, erase_throw
g++ -std=c++20 -fsyntax-only audit\lit_probe_orig.cpp   # rc=0: переполнение литералов принимается оригиналом
g++ -std=c++20 -fsyntax-only audit\lit_probe.cpp        # rc!=0: исправленный заголовок отклоняет
```

Сравнение бенчмарков:

```powershell
g++ -std=c++20 -O2 -pthread -DUSE_PM audit\bench_orig_wrap.cpp -o audit\bench_orig.exe
g++ -std=c++20 -O2 -pthread -DUSE_PM bench_cmp.cpp -o audit\bench_pm.exe
.\audit\bench_orig.exe --only pairs32 --reps 5 --threads 4
.\audit\bench_pm.exe   --only pairs32 --reps 5 --threads 4
```
