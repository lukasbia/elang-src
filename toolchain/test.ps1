param(
    [string]$BuildDir = 'build',
    [string]$Filter = ''
)

$ErrorActionPreference = 'Stop'

if (-not (Get-Command 'ctest.exe' -ErrorAction SilentlyContinue)) {
    throw 'ctest.exe is not available on PATH. Install CMake with CTest support.'
}

if (-not (Test-Path (Join-Path $BuildDir 'CTestTestfile.cmake'))) {
    throw "CTest configuration was not found in '$BuildDir'. Configure the project with toolchain/build.ps1 first."
}

$testArgs = @('--test-dir', $BuildDir, '--output-on-failure', '--parallel', '2')
if ($Filter) {
    $testArgs += @('-R', $Filter)
}

& ctest @testArgs
if ($LASTEXITCODE -ne 0) {
    throw "CTest failed with exit code $LASTEXITCODE."
}
