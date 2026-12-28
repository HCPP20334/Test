import pathlib, difflib, sys
stable = pathlib.Path(r"C:\Users\Администратор\.rustup\toolchains\stable-x86_64-pc-windows-msvc\lib\rustlib\src\rust\library")
nightly = pathlib.Path(r"C:\Users\Администратор\.rustup\toolchains\nightly-x86_64-pc-windows-msvc\lib\rustlib\src\rust\library")
rel = []
for base in ["core", "alloc", "std"]:
    for p in (stable / base / "src").rglob("*.rs"):
        rp = p.relative_to(stable)
        np = nightly / rp
        if not np.exists():
            continue
        a = p.read_text(encoding="utf-8", errors="replace").splitlines()
        b = np.read_text(encoding="utf-8", errors="replace").splitlines()
        if a != b:
            sm = difflib.SequenceMatcher(None, a, b)
            adds = dels = 0
            for tag, i1, i2, j1, j2 in sm.get_opcodes():
                if tag in ("replace", "delete"): dels += i2-i1
                if tag in ("replace", "insert"): adds += j2-j1
            rel.append((str(rp), adds, dels, len(a), len(b)))
rel.sort(key=lambda x: -(x[1]+x[2]))
print("changed files", len(rel))
for r in rel:
    print(f"{r[1]+r[2]:4d} (+{r[1]}/-{r[2]}) {r[0]}")
