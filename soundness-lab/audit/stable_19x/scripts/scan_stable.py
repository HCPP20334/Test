import re, pathlib, sys, json

root = pathlib.Path(r"C:\Users\Администратор\.rustup\toolchains\stable-x86_64-pc-windows-msvc\lib\rustlib\src\rust\library")
crates = ["core", "alloc", "std"]
pat_since = re.compile(r'#\[(?:stable|const_stable)\([^\]]*since\s*=\s*"1\.(\d+)\.0"')
pat_fn = re.compile(r'^\s*(?:pub(?:\([^)]*\))?\s+)?(?:const\s+)?(?:unsafe\s+)?fn\s+([A-Za-z0-9_]+)|^\s*(?:pub(?:\([^)]*\))?\s+)?(?:const\s+)?unsafe\s+trait\s+([A-Za-z0-9_]+)|^\s*(?:pub(?:\([^)]*\))?\s+)?struct\s+([A-Za-z0-9_]+)|^\s*(?:pub(?:\([^)]*\))?\s+)?impl')

results = []
for crate in crates:
    base = root / crate / "src"
    for path in base.rglob("*.rs"):
        # skip tests/benches maybe still keep
        try:
            text = path.read_text(encoding="utf-8", errors="replace")
        except Exception:
            continue
        lines = text.splitlines()
        active = None
        pending = []
        for i, line in enumerate(lines):
            m = pat_since.search(line)
            if m and int(m.group(1)) >= 90:
                active = int(m.group(1))
                pending = [(i+1, line.strip())]
                # include following attribute//doc lines up to fn/struct/impl within 8 lines
                for j in range(i+1, min(len(lines), i+12)):
                    l = lines[j]
                    if pat_fn.match(l):
                        pending.append((j+1, l.strip()))
                        # determine if next ~80 lines contain unsafe
                        body = "\n".join(lines[j:min(len(lines), j+120)])
                        has_unsafe = "unsafe" in body
                        results.append({
                            "crate": crate,
                            "file": str(path.relative_to(root)),
                            "line": j+1,
                            "since": f"1.{active}",
                            "sig": l.strip(),
                            "unsafe_near": has_unsafe,
                        })
                        break
                    elif l.strip().startswith("pub ") or l.strip().startswith("fn ") or l.strip().startswith("impl") or l.strip().startswith("struct "):
                        break
                    elif not (l.strip().startswith("#[") or l.strip().startswith("///") or l.strip().startswith("//") or l.strip() == "" or l.strip().startswith("where") or l.strip().startswith("pub")):
                        # multiline signature
                        pass
print("total", len(results))
from collections import Counter
print(Counter(r["since"] for r in results))
with open(r"C:\Users\Администратор\AppData\Local\Temp\opencode\stable_19x.json", "w", encoding="utf-8") as f:
    json.dump(results, f, ensure_ascii=False, indent=2)
for r in results:
    if r["unsafe_near"]:
        print(f"{r['since']} {r['file']}:{r['line']} {r['sig'][:140]}")
