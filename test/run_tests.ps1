# SPDX-License-Identifier: GPL-3.0-or-later
# Builds and runs all the tests. The rules are in docs/BEHAVIOR.md.
param(
    [string]$NppExe = '',        # notepad++.exe for the real Notepad++ tests, of the same Arch. Once given, the build folder remembers it
    [ValidateSet('x64', 'x86', 'arm64')][string]$Arch = 'x64',
    [string]$Filter = '',        # for example "*H06*"
    [int]$Repeat = 1,
    [int]$Jobs = 6,              # groups of tests that run at the same time
    [string]$Plugin = '',        # DLL to test instead of the one just built
    [string]$Build = "$PSScriptRoot/../build$(if ($Arch -ne 'x64') { "-$Arch" })"
)
$ErrorActionPreference = 'Stop'
$root = Resolve-Path "$PSScriptRoot/.."
$configure = @('-S', "$root", '-B', $Build, '-A', @{ x64 = 'x64'; x86 = 'Win32'; arm64 = 'ARM64' }[$Arch])
if ($NppExe) { $configure += "-DNPP_EXE=$((Resolve-Path $NppExe).Path)" }
# On Windows Server, WebView2 does not start on the separate desktop that the tests use.
if ((Get-CimInstance Win32_OperatingSystem).ProductType -ne 1) { $configure += '-DNPP_BROWSER_ON_USER_DESKTOP=ON' }
cmake @configure | Out-Null
if ($LASTEXITCODE) { throw 'cmake configure failed' }
cmake --build $Build --config Release --parallel
if ($LASTEXITCODE) { throw 'build failed' }
if ($Arch -eq 'arm64' -and [Runtime.InteropServices.RuntimeInformation]::OSArchitecture -ne 'Arm64') {
    'Built. The tests were not run, because they need Windows on ARM64.'
    exit
}

$output = Join-Path $Build 'test-output'
if (Test-Path $output) { Get-ChildItem $output -Include *.bmp, *.txt -Recurse | Remove-Item }
$previous = $env:NPP_TEST_PLUGIN
if ($Plugin) { $env:NPP_TEST_PLUGIN = (Resolve-Path $Plugin).Path }
$failed = $false
try {
    for ($i = 1; $i -le $Repeat; $i++) {
        if ($Repeat -gt 1) { "== run $i of $Repeat" }
        if ($Filter) {
            foreach ($test in Get-ChildItem "$Build/Release/*_test.exe") {
                & $test.FullName "--gtest_filter=$Filter" --gtest_brief=1
                if ($LASTEXITCODE) { $failed = $true }
            }
        } else {
            ctest --test-dir $Build -C Release -j $Jobs --output-on-failure
            if ($LASTEXITCODE) { $failed = $true }
        }
    }
} finally { $env:NPP_TEST_PLUGIN = $previous }
if ($failed) {
    if (Test-Path $output) { "Failures are recorded in $((Resolve-Path $output).Path)" }
    exit 1
}
