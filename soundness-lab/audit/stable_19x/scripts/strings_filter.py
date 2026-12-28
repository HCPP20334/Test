import re,sys,pathlib
p=pathlib.Path(sys.argv[1]).read_bytes()
for m in re.finditer(rb"[ -~]{6,}", p):
    s=m.group().decode("ascii","ignore")
    if any(k in s for k in ["sysroot","rust-src","RUST_SRC","MIRI_SYSROOT","build-std","print-sysroot"]):
        print(s[:250])
