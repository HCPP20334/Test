import pathlib, difflib, re
stable = pathlib.Path(r"C:\Users\Администратор\.rustup\toolchains\stable-x86_64-pc-windows-msvc\lib\rustlib\src\rust\library")
nightly = pathlib.Path(r"C:\Users\Администратор\.rustup\toolchains\nightly-x86_64-pc-windows-msvc\lib\rustlib\src\rust\library")
pat = re.compile(r"(regression|soundness|double.?free|use.after.free|dangling|unsound|memory safety|corrupt|fix(es|ed)? #|issue #|#[0-9]{5,})", re.I)
for base in ["alloc","core","std"]:
    for p in sorted((stable/base/"src").rglob("*.rs")):
        rp = p.relative_to(stable)
        np = nightly/rp
        if not np.exists(): continue
        s = str(rp).replace("\\","/")
        if any(x in s for x in ["/sys/","/fs/","/net/","/time/","/process/","/os/"]): continue
        a = p.read_text(encoding="utf-8", errors="replace").splitlines()
        b = np.read_text(encoding="utf-8", errors="replace").splitlines()
        if a == b: continue
        diff = list(difflib.unified_diff(a,b,lineterm="",n=1))
        hits=[]; cur=None
        for i,line in enumerate(diff):
            if line.startswith("+") and not line.startswith("+++"):
                text=line[1:]
                if pat.search(text) and any(k in text.lower() for k in ["regression","soundness","double","dangling","unsound","corrupt","#1","#16","#15","#14","#13","#12","#11","#10","use-after","abort","panic","leak"]):
                    # get hunk header before
                    hdr=""
                    for j in range(i,-1,-1):
                        if diff[j].startswith("@@"): hdr=diff[j]; break
                    hits.append((hdr,text.strip()))
        if hits:
            print("===", s)
            for h,t in hits[:25]: print("  ", h, "|", t[:200])
