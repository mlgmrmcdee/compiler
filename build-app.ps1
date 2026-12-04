$ErrorActionPreference = 'Stop'

Push-Location $PSScriptRoot

try {
    if ($env:VSCMD_ARG_TGT_ARCH -ne 'x64') {
        throw 'Use x64 Native Tools Command Prompt'
    }

    cmake -S . -B out/package-release -G Ninja `
        -DCMAKE_BUILD_TYPE=Release `
        -DCOMPILER_ENABLE_GTEST=OFF `
        -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded

    if ($LASTEXITCODE -ne 0) {
        throw 'CMake configuration failed'
    }

    cmake --build out/package-release `
        --target compiler

    if ($LASTEXITCODE -ne 0) {
        throw 'C++ build failed'
    }

    Copy-Item `
        'out/package-release/bin/compiler.exe' `
        'gui/bin/compiler.exe' -Force

    Push-Location gui

    try {
        npm.cmd run dist

        if ($LASTEXITCODE -ne 0) {
            throw 'Application packaging failed'
        }
    }
    finally {
        Pop-Location
    }

    Write-Host ''
    Write-Host 'APPLICATION BUILD COMPLETED' `
        -ForegroundColor Green

    Get-ChildItem dist -Filter '*.exe'
}
finally {
    Pop-Location
}