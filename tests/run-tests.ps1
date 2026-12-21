$compiler = "C:\Program Files\Windhawk\Compiler"
foreach ($target in "x86_64", "i686") {
    $runtime = "$compiler\$target-w64-mingw32\bin"
    $workDir = Join-Path $env:TEMP "free-resize-tests\$target"
    New-Item -ItemType Directory -Force $workDir | Out-Null
    $testsExcludedByModHeader = Join-Path $workDir "windhawk.exe"
    & "$compiler\bin\clang++.exe" --target=$target-w64-mingw32 -std=c++23 -DUNICODE -D_UNICODE -DWINVER=0x0A00 -D_WIN32_WINNT=0x0A00 -DWH_MOD -include windhawk_api.h -Wno-pragma-pack -I "$compiler\include" -o $testsExcludedByModHeader "$PSScriptRoot\mod_tests.cpp" -lcomctl32 -luser32
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    foreach ($library in "libc++", "libunwind") { Copy-Item "$runtime\$library.dll" "$workDir\$library.whl" -Force }
    Write-Host -NoNewline "${target}: "
    & $testsExcludedByModHeader
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}
