[CmdletBinding()]
param()

$ErrorActionPreference = "Stop"
$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
$bleDir = Join-Path $repoRoot "firmware\esp32s3_switch2_bridge\main\ble"
$testSource = Join-Path $PSScriptRoot "ble_lifecycle_test.c"
$lifecycleSource = Join-Path $bleDir "ble_lifecycle.c"
$buildDir = Join-Path $repoRoot "work\b\tests\ble_lifecycle"
$exePath = Join-Path $buildDir "ble_lifecycle_test.exe"

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path -LiteralPath $vswhere)) {
    throw "Visual Studio locator not found: $vswhere"
}
$vsPath = & $vswhere -latest -products * `
    -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
    -property installationPath
if (-not $vsPath) {
    throw "Visual Studio C++ build tools are not installed"
}
$vcVars = Join-Path $vsPath "VC\Auxiliary\Build\vcvars64.bat"
$environmentCapture = Join-Path $PSScriptRoot "capture_msvc_environment.cmd"
$environmentLines = & $env:ComSpec /d /c $environmentCapture $vcVars
if ($LASTEXITCODE -ne 0) {
    throw "Visual Studio environment setup failed with exit code $LASTEXITCODE"
}
foreach ($line in $environmentLines) {
    $separator = $line.IndexOf("=")
    if ($separator -gt 0) {
        Set-Item -Path ("Env:" + $line.Substring(0, $separator)) `
            -Value $line.Substring($separator + 1)
    }
}

New-Item -ItemType Directory -Path $buildDir -Force | Out-Null
$cl = (Get-Command cl.exe -ErrorAction Stop).Source
Push-Location $buildDir
try {
    & $cl /nologo /W4 /WX /std:c11 `
        "/I$bleDir" `
        $testSource `
        $lifecycleSource `
        "/Fe:$exePath"
    if ($LASTEXITCODE -ne 0) {
        throw "Native BLE lifecycle test compilation failed with exit code $LASTEXITCODE"
    }
    & $exePath
    if ($LASTEXITCODE -ne 0) {
        throw "Native BLE lifecycle tests failed with exit code $LASTEXITCODE"
    }
} finally {
    Pop-Location
}
