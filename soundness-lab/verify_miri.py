import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPROS = os.path.join(HERE, "repros")
OUT = os.path.join(HERE, "miri-results")
os.makedirs(OUT, exist_ok=True)

# Cargo project with one binary per repro is created by build_miri_lab.py.
LAB = os.path.join(HERE, "miri-lab")

names = sorted(f[:-3] for f in os.listdir(REPROS) if f.endswith(".rs"))
if len(sys.argv) > 1:
    names = [n for n in names if n in sys.argv[1:]]

summary = []
for name in names:
    p = subprocess.run(
        ["cargo", "+nightly", "miri", "run", "--quiet", "--bin", "v" + name],
        cwd=LAB,
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
    )
    out = p.stdout + p.stderr
    result_path = os.path.join(OUT, name + ".txt")
    with open(result_path, "w", encoding="utf-8") as f:
        f.write(out)
    ub = "Undefined Behavior" in out
    rejected = "error[" in out and p.returncode != 0 and not ub
    status = "UB" if ub else ("REJECTED" if rejected else "NO_UB(exit=%d)" % p.returncode)
    summary.append((name, status, out.splitlines()[:1]))
    print(name, status, out.splitlines()[:1])

print("\nSUMMARY")
for name, status, _ in summary:
    print(f"{name}: {status}")
