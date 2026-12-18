#requires -Version 5.1
param(
    [ValidateSet('all','rp','c5','test')][string]$Target = 'all',
    [ValidateSet('board','link','custom')][string]$ProfileName = 'board',
    [string]$ConfigFile = '',
    [string]$Sdk = $env:PICO_SDK_PATH,
    [string]$EimConfig = '',
    [switch]$LibrariesOnly,
    [ValidateRange(1,256)][int]$Jobs = 8
)
$ErrorActionPreference = 'Stop'
if ($ConfigFile) { $ConfigFile = (Resolve-Path -LiteralPath $ConfigFile).Path.Replace('\','/') }
if (!$Sdk) { $Sdk = [Environment]::GetEnvironmentVariable('PICO_SDK_PATH','User') }
$options = @("-DRPESP_PROFILE=$ProfileName", "-DRPESP_CONFIG_FILE:FILEPATH=$ConfigFile", "-DRPESP_JOBS=$Jobs")
if ($Sdk -and $Target -in 'rp','all') {
    $options += "-DPICO_SDK_PATH:PATH=$((Resolve-Path -LiteralPath $Sdk).Path.Replace('\','/'))"
}
if ($Target -in 'c5','all') {
    if (!$EimConfig -and !$env:IDF_PYTHON_ENV_PATH -and $env:IDF_TOOLS_PATH) {
        $defaultEim = Join-Path $env:IDF_TOOLS_PATH 'eim_idf.json'
        if (Test-Path -LiteralPath $defaultEim) { $EimConfig = $defaultEim }
    }
    if ($EimConfig) { $EimConfig = (Resolve-Path -LiteralPath $EimConfig).Path.Replace('\','/') }
    $options += "-DRPESP_EIM_CONFIG:FILEPATH=$EimConfig"
}
[string[]]$targets = switch ($Target) {
    'test' { 'check' }
    'rp'   { 'rp2350' }
    'c5'   { 'esp32c5' }
    'all'  { 'check'; 'firmware' }
}
if ($LibrariesOnly) { $options += '-DRPESP_BUILD_EXAMPLES=OFF' }
if ($Target -in 'rp','c5') { $options += '-DBUILD_TESTING=OFF' }
Push-Location -LiteralPath $PSScriptRoot
try {
    cmake --preset default @options
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    cmake --build build --parallel $Jobs --target @targets
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
} finally {
    Pop-Location
}
