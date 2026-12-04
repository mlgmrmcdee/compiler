$ErrorActionPreference = 'Stop'

$gui = Join-Path $PSScriptRoot 'gui'
$exe = Join-Path $gui 'bin/compiler.exe'

if (!(Test-Path $exe)) {
    throw 'Build compiler.exe in Visual Studio first'
}

if (!(Get-Command npm.cmd -ErrorAction SilentlyContinue)) {
    throw 'Install Node.js LTS first'
}

Push-Location $gui

try {
    if (!(Test-Path 'node_modules/electron')) {
        npm.cmd install

        if ($LASTEXITCODE -ne 0) {
            throw 'npm install failed'
        }
    }

    npm.cmd start
} finally {
    Pop-Location
}