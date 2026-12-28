import pathlib, difflib, sys
stable = pathlib.Path(r"C:\Users\Администратор\.rustup\toolchains\stable-x86_64-pc-windows-msvc\lib\rustlib\src\rust\library")
nightly = pathlib.Path(r"C:\Users\Администратор\.rustup\toolchains\nightly-x86_64-pc-windows-msvc\lib\rustlib\src\rust\library")
for rp in sys.argv[1:]:
    a = (stable/rp).read_text(encoding="utf-8", errors="replace").splitlines()
    b = (nightly/rp).read_text(encoding="utf-8", errors="replace").splitlines()
    diff = list(difflib.unified_diff(a, b, fromfile="stable/"+rp, tofile="nightly/"+rp, lineterm="", n=3))
    print("\n".join(diff))
