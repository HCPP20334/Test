import pathlib, difflib, re
stable = pathlib.Path(r"C:\Users\Администратор\.rustup\toolchains\stable-x86_64-pc-windows-msvc\lib\rustlib\src\rust\library")
nightly = pathlib.Path(r"C:\Users\Администратор\.rustup\toolchains\nightly-x86_64-pc-windows-msvc\lib\rustlib\src\rust\library")
pat = re.compile(r"(regression|soundness|double.?free|use.after.free|dangling|unsound|memory safety|\bUB\b|abort|panic.*leav|inconsistent|corrupt)", re.I)
for base in ["alloc","core","std"]:
    for p in sorted((stable/base/"src").rglob("*.rs")):
        rp = p.relative_to(stable)
        np = nightly/rp
        if not np.exists(): continue
        if any(x in str(rp).replace("\\","/") for x in ["/sys/","/fs/","/net/","/time/","/process/","/os/"]): continue
        a = p.read_text(encoding="utf-8", errors="replace").splitlines()
        b = np.read_text(encoding="utf-8", errors="replace").splitlines()
        if a == b: continue
        diff = difflib.unified_diff(a,b,lineterm="",n=0)
        hits=[]
        for line in diff:
            if line.startswith("+") and not line.startswith("+++") and pat.search(line):
                hits.append(line[1:].strip())
        if hits:
            print("===", str(rp))
            for h in hits[:15]: print("   ", h[:220])
