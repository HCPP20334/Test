$ErrorActionPreference = "Continue"
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location (Split-Path -Parent $root)  # cpp/bench
$gxx = "g++"
$audit = Join-Path (Get-Location) "audit"
$fail = 0

function Invoke-ExpectOk([string]$name, [string]$exe, [string]$argList) {
    $out = & $exe $argList 2>&1
    $rc = $LASTEXITCODE
    $text = ($out | Out-String)
    if ($rc -eq 0) { Write-Host "[OK]   $name" }
    else { Write-Host "[FAIL] $name (exit $rc)"; Write-Host $text; $script:fail++ }
}

Write-Host "== build audit_test =="
& $gxx -std=c++20 -O2 -pthread "$audit\audit_test.cpp" -o "$audit\audit_test.exe" 2>&1 | Out-Null
if (-not (Test-Path "$audit\audit_test.exe")) { Write-Host "[FAIL] build audit_test"; exit 1 }

foreach ($m in @("alloc_sweep","aligned_contract","overaligned_api","nontrivial_vec","pm_new_throw",
                 "vec_exceptions","literals_ok","stress_raw_threads","stress_pptr_threads",
                 "stress_pptr_churn","pptr_handle_race")) {
    Invoke-ExpectOk "audit_test $m" "$audit\audit_test.exe" $m
}

Write-Host "== audit_test vec_ref_revive (expect UAF abort) =="
$out = & "$audit\audit_test.exe" vec_ref_revive 2>&1
$rc = $LASTEXITCODE
$text = ($out | Out-String)
if ($rc -ne 0 -and $text -match "UAF detected") { Write-Host "[OK]   vec_ref_revive aborted with UAF" }
else { Write-Host "[FAIL] vec_ref_revive expected UAF abort, rc=$rc"; Write-Host $text; $fail++ }

Write-Host "== build fallback_test (-DPM_CHECKED_FALLBACK) =="
& $gxx -std=c++20 -O2 -pthread -DPM_CHECKED_FALLBACK "$audit\fallback_test.cpp" -o "$audit\fallback_test.exe" 2>&1 | Out-Null
if (Test-Path "$audit\fallback_test.exe") { Invoke-ExpectOk "fallback_checked" "$audit\fallback_test.exe" "" }
else { Write-Host "[FAIL] build fallback_test"; $fail++ }

Write-Host "== literal compile-fail cases =="
Get-ChildItem "$audit\lit_cases\*.cpp" | ForEach-Object {
    & $gxx -std=c++20 -fsyntax-only $_.FullName 2>&1 | Out-Null
    $rc = $LASTEXITCODE
    if ($rc -ne 0) { Write-Host "[OK]   $($_.Name) rejected" }
    else { Write-Host "[FAIL] $($_.Name) compiled (overflow not detected)"; $fail++ }
}

Write-Host "== static init order (2 TUs, b linked before main) =="
& $gxx -std=c++20 -O2 -pthread "$audit\static_init_b.cpp" "$audit\static_init_main.cpp" -o "$audit\static_init.exe" 2>&1 | Out-Null
if (Test-Path "$audit\static_init.exe") { Invoke-ExpectOk "static_init" "$audit\static_init.exe" "" }
else { Write-Host "[FAIL] build static_init"; $fail++ }

Write-Host "== ptype_ex (--func, --crash) =="
& $gxx -std=c++20 -O2 -pthread ptype_ex.cpp -o "$audit\ptype_ex_gpp.exe" 2>&1 | Out-Null
if (Test-Path "$audit\ptype_ex_gpp.exe") {
    Invoke-ExpectOk "ptype_ex --func" "$audit\ptype_ex_gpp.exe" "--func"
    Invoke-ExpectOk "ptype_ex --crash" "$audit\ptype_ex_gpp.exe" "--crash"
} else { Write-Host "[FAIL] build ptype_ex"; $fail++ }

Write-Host "== bench_cmp --check (-DUSE_PM) =="
& $gxx -std=c++20 -O2 -pthread -DUSE_PM bench_cmp.cpp -o "$audit\bench_pm.exe" 2>&1 | Out-Null
if (Test-Path "$audit\bench_pm.exe") { Invoke-ExpectOk "bench_cmp --check" "$audit\bench_pm.exe" "--check" }
else { Write-Host "[FAIL] build bench_cmp"; $fail++ }

if ($fail -eq 0) { Write-Host "ALL AUDIT TESTS PASSED"; exit 0 }
Write-Host "AUDIT FAILURES: $fail"; exit 1
