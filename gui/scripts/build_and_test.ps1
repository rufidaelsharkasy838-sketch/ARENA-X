param(
    [ValidateSet("Debug", "Release")]
    [string]$BuildType = "Release",
    [switch]$RunBenchmarks
)

$ErrorActionPreference = "Stop"
$RepoRoot = Split-Path -Parent $PSScriptRoot
$BuildDir = Join-Path $RepoRoot "build"

$GccPath = "C:\msys64\ucrt64\bin\gcc.exe"
if (Test-Path $GccPath) {
    $env:PATH = "C:\msys64\ucrt64\bin;" + $env:PATH
    $Generator = if (Get-Command ninja -ErrorAction SilentlyContinue) { "Ninja" } else { "MinGW Makefiles" }
    cmake -S $RepoRoot -B $BuildDir -G $Generator -DCMAKE_BUILD_TYPE=$BuildType -DCMAKE_C_COMPILER=gcc -DARENA_X_BUILD_GUI=ON
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    cmake --build $BuildDir
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    ctest --test-dir $BuildDir --output-on-failure
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
} else {
    $VcVars = "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
    if (-not (Test-Path $VcVars)) {
        throw "Neither MSYS2 UCRT64 GCC ($GccPath) nor Visual Studio vcvars64.bat ($VcVars) was found."
    }
    Write-Warning "MSYS2 UCRT64 GCC not found at $GccPath; building with Visual Studio 2022 x64 C17 + Ninja."
    $Cmd = "call `"$VcVars`" && cmake -S `"$RepoRoot`" -B `"$BuildDir`" -G Ninja -DCMAKE_BUILD_TYPE=$BuildType -DARENA_X_BUILD_GUI=ON && cmake --build `"$BuildDir`" && ctest --test-dir `"$BuildDir`" --output-on-failure"
    cmd /c $Cmd
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

if ($RunBenchmarks) {
    $ResultsDir = Join-Path $RepoRoot "benchmarks\results"
    New-Item -ItemType Directory -Force -Path $ResultsDir | Out-Null
    $CsvOut = Join-Path $ResultsDir "benchmark_results.csv"

    $BenchExe = Join-Path $BuildDir "bench_arena.exe"
    if (-not (Test-Path $BenchExe)) {
        $BenchExe = Join-Path $BuildDir "$BuildType\bench_arena.exe"
    }
    & $BenchExe --out $CsvOut
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}
