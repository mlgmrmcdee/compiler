param(
    [string]$BuildDir = "out/build/x64-debug"
)

$ErrorActionPreference = "Stop"

Push-Location $PSScriptRoot

try {
    if (!(Test-Path "$BuildDir/CMakeCache.txt")) {
        throw "Configure CMake in Visual Studio first"
    }

    cmake --build $BuildDir --config Debug

    if ($LASTEXITCODE -ne 0) {
        throw "Build failed"
    }

    ctest `
        --test-dir $BuildDir `
        -C Debug `
        --output-on-failure `
        --no-tests=error

    if ($LASTEXITCODE -ne 0) {
        throw "Tests failed"
    }

    Write-Host ""
    Write-Host "ALL TESTS PASSED" -ForegroundColor Green
}
finally {
    Pop-Location
}