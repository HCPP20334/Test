import pathlib, difflib, re, sys
stable = pathlib.Path(r"C:\Users\Администратор\.rustup\toolchains\stable-x86_64-pc-windows-msvc\lib\rustlib\src\rust\library")
nightly = pathlib.Path(r"C:\Users\Администратор\.rustup\toolchains\nightly-x86_64-pc-windows-msvc\lib\rustlib\src\rust\library")
for rel in sys.argv[1:]:
    a=(stable/rel).read_text(encoding="utf-8",errors="replace").splitlines()
    b=(nightly/rel).read_text(encoding="utf-8",errors="replace").splitlines()
    d=list(difflib.unified_diff(a,b,fromfile="stable/"+rel,tofile="nightly/"+rel,lineterm="",n=2))
    print("="*20, rel, f"({len(d)} diff lines)")
    out=[]
    for line in d:
        if line.startswith("+++") or line.startswith("---"): continue
        if line.startswith("+") or line.startswith("-"):
            t=line[1:].strip()
            if not t: continue
            if t.startswith(("//","///","//!","#[")): continue
            if "ignore-tidy-undocumented-unsafe" in t: continue
            if "AllocatorClone" in t or "allocator_ext" in t or "Allocator + Clone" in t or "AllocatorClone" in t: 
                continue
            out.append(line[:220])
        elif line.startswith("@@"):
            out.append(line)
    if len(out)>200: out=out[:200]+["...TRUNC..."]
    print("\n".join(out))
