# Архив исходников и артефактов аудита

Полный журнал работ — в корневом [`../WORKLOG.md`](../WORKLOG.md).

## Содержимое

- `stable_19x/` — инвентаризация новых API 1.90–1.99 и diff stable ↔ nightly:
  - `AUDIT.md` — таблица проверенных кандидатов и выводы;
  - `stable_19x.json`, `stable_19x_unsafe.json` — результаты сканирования;
  - `scan_out.utf8.txt`, `scan2_out.utf8.txt` — вывод сканеров;
  - `regressions.utf8.txt`, `diff_summary.utf8.txt` — сравнение stable/nightly;
  - `trustedlen.txt` — список реализаций `TrustedLen`;
  - `scripts/` — архивные Python-скрипты (содержат локальные пути автора).
- `btree_split_off/` — эксперименты с `BTreeMap::split_off` и паникой
  компаратора (#158165): исходники, описание, логи Miri.
- `let_chain_probes/` — исходники и результаты let-chain/`RefCell` пробников
  `lc01`–`lc06`.
- `vecdeque_into_iter/` — `VecDeque` из исчерпанного `vec::IntoIter`
  (#162452, исправлено в 1.100.0): repro `v15`, crash-пробник, нативные
  логи и Miri-логи (stock nightly + custom sysroot со stable-1.99
  функциями).
- `match_guard_fake_borrows/` — match guards и fake borrows: `v16`
  (#161578, open; null box) и `v17` (#160599, исправлено PR #160902 в
  1.101.0; null reference) — исходники, описание, нативные логи и
  Miri-логи.

Все текстовые логи, изначально сохранённые PowerShell в UTF-16, перекодированы
в UTF-8; исходники `.rs` и `.py` скопированы без изменения логики.
