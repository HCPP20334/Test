import re, pathlib, json

root = pathlib.Path(r"C:\Users\Администратор\.rustup\toolchains\stable-x86_64-pc-windows-msvc\lib\rustlib\src\rust\library")
crates = ["core", "alloc", "std"]
pat_since = re.compile(r'#\[(?:stable|const_stable)\([^\]]*since\s*=\s*"1\.(\d+)\.0"')
pat_fn = re.compile(r'^\s*(?:pub(?:\([^)]*\))?\s+)?(const\s+)?(unsafe\s+)?fn\s+([A-Za-z0-9_]+)')

def strip_comments_strings(s):
    # rough removal of line comments, block comments, strings/chars
    s = re.sub(r'//[^\n]*', '', s)
    s = re.sub(r'/\*.*?\*/', '', s, flags=re.S)
    s = re.sub(r'r#*"[\s\S]*?"#*', '""', s)
    s = re.sub(r'"(?:\\.|[^"\\])*"', '""', s)
    s = re.sub(r"'(?:\\.|[^'\\])'", "''", s)
    return s

def body_has_unsafe(lines, sig_idx):
    # collect until first '{' from sig_idx
    text = ""
    i = sig_idx
    while i < len(lines) and i < sig_idx + 40:
        text += lines[i] + "\n"
        if '{' in lines[i] or ';' in lines[i]:
            break
        i += 1
    pos = text.find('{')
    if pos < 0:
        return None
    # brace balance over source from that '{'
    rest = "\n".join(lines[sig_idx:])[pos:]
    rest = strip_comments_strings(rest)
    depth = 0
    end = None
    for j, ch in enumerate(rest):
        if ch == '{': depth += 1
        elif ch == '}':
            depth -= 1
            if depth == 0:
                end = j+1
                break
    body = rest[:end] if end else rest[:4000]
    return 'unsafe' in body, body[:200]

results = []
for crate in crates:
    base = root / crate / "src"
    for path in list(base.rglob("*.rs")) + list((root / "vendor").rglob("*.rs")) if crate == "std" else base.rglob("*.rs"):
        if "tests" in path.parts or "benches" in path.parts:
            continue
        try:
            text = path.read_text(encoding="utf-8", errors="replace")
        except Exception:
            continue
        lines = text.splitlines()
        for i, line in enumerate(lines):
            m = pat_fn.match(line)
            if not m:
                continue
            is_const, is_unsafe, name = m.groups()
            if is_unsafe:
                continue
            # look back up to 25 lines for stable since >= 90, stop at non-attribute/comment/blank or item
            since = None
            for k in range(i-1, max(-1, i-30), -1):
                l = lines[k].strip()
                ms = pat_since.search(lines[k])
                if ms:
                    since = int(ms.group(1)); break
                if l == "" or l.startswith("//") or l.startswith("#["):
                    continue
                if l.startswith("///") or l.startswith("//!"):
                    continue
                break
            if since is None or since < 90:
                continue
            r = body_has_unsafe(lines, i)
            if r and r[0]:
                results.append({
                    "crate": crate, "file": str(path.relative_to(root)), "line": i+1,
                    "since": f"1.{since}", "sig": line.strip(), "snippet": r[1],
                })
print("safe fns since 1.90 with unsafe in body:", len(results))
with open(r"C:\Users\Администратор\AppData\Local\Temp\opencode\stable_19x_unsafe.json", "w", encoding="utf-8") as f:
    json.dump(results, f, ensure_ascii=False, indent=2)
for r in results:
    print(f"{r['since']} {r['file']}:{r['line']} {r['sig'][:150]}")
