import os, subprocess, sys, shutil, time

BASE = r"C:\Users\Администратор\AppData\Local\Temp\opencode"
PROBES = os.path.join(BASE, "probes")
PROJ = os.path.join(BASE, "probe2024")
RES = os.path.join(BASE, "probe_results")
os.makedirs(RES, exist_ok=True)

names = sorted(f[:-3] for f in os.listdir(PROBES) if f.endswith(".rs"))
if len(sys.argv) > 1:
    names = [n for n in names if n in sys.argv[1:]]

for name in names:
    src = os.path.join(PROBES, name + ".rs")
    dst = os.path.join(PROJ, "src", "main.rs")
    shutil.copyfile(src, dst)
    t0 = time.time()
    try:
        p = subprocess.run(
            ["cargo", "+nightly", "miri", "run", "--quiet"],
            cwd=PROJ, capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=180,
        )
        out = p.stdout + p.stderr
        rc = p.returncode
    except subprocess.TimeoutExpired as e:
        def dec(x):
            if x is None:
                return ""
            return x.decode("utf-8", "replace") if isinstance(x, bytes) else x
        out = "TIMEOUT\n" + dec(e.stdout) + dec(e.stderr)
        rc = -999
    dt = time.time() - t0
    with open(os.path.join(RES, name + ".txt"), "w", encoding="utf-8") as f:
        f.write(out)
    if "Undefined Behavior" in out:
        status = "UB"
    elif "error[E" in out or ("\nerror: " in out and "Undefined Behavior" not in out):
        firsterr = [l for l in out.splitlines() if l.startswith("error")]
        status = "REJECTED: " + (firsterr[0][:140] if firsterr else "?")
    elif "panicked" in out:
        pl = [l for l in out.splitlines() if "panicked" in l]
        status = "PANIC: " + (pl[0][:120] if pl else "?")
    elif "TIMEOUT" in out:
        status = "TIMEOUT"
    else:
        status = f"NO_UB(exit={rc})"
    print(f"{name:40s} {dt:5.1f}s  {status}")
