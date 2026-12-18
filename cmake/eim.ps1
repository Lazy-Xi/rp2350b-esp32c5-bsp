# Keep IDF's Python, CMake and toolchain isolated from the host and Pico builds.
$ErrorActionPreference = 'Stop'
$eimFile, $cmakeArgs = $args
$idf = (Get-Content -LiteralPath $eimFile -Raw -Encoding UTF8 | ConvertFrom-Json).idfInstalled |
    Where-Object name -eq 'v6.1' | Select-Object -First 1
if (!$idf) { throw "Missing ESP-IDF v6.1 in $eimFile" }
. $idf.activationScript
$env:PYTHONUTF8 = '1'
if ($cmakeArgs[0] -eq '-S') {
    $python = Join-Path $env:IDF_PYTHON_ENV_PATH 'Scripts/python.exe'
    $cmakeArgs += "-DPYTHON=$python"
}
cmake @cmakeArgs
exit $LASTEXITCODE
