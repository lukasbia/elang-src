param(
    [string]$BuildDir = 'build',
    [string]$Filter = '',
    [int]$TestTimeoutSeconds = 300
)

$ErrorActionPreference = 'Stop'

if (-not (Get-Command 'ctest.exe' -ErrorAction SilentlyContinue)) {
    throw 'ctest.exe is not available on PATH. Install CMake with CTest support.'
}

if (-not (Test-Path (Join-Path $BuildDir 'CTestTestfile.cmake'))) {
    throw "CTest configuration was not found in '$BuildDir'. Configure the project with toolchain/build.ps1 first."
}

if ($TestTimeoutSeconds -lt 1) {
    throw 'TestTimeoutSeconds must be greater than zero.'
}

$testArgs = @(
    '--test-dir', $BuildDir,
    '--output-on-failure',
    '--parallel', '2',
    '--timeout', "$TestTimeoutSeconds"
)
if ($Filter) {
    $testArgs += @('-R', $Filter)
}

Write-Host "Running CTest in '$BuildDir' (per-test timeout: $TestTimeoutSeconds seconds)."
& ctest @testArgs
if ($LASTEXITCODE -ne 0) {
    throw "CTest failed or timed out with exit code $LASTEXITCODE."
}
