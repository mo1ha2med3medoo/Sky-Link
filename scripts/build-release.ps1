<#
  Builds the API in Release mode. Use this build for demos: it is much faster than the Debug build, and the
  benchmarks page shows real timings (the Debug build makes our algorithms look slow).

    .\scripts\build-release.ps1              configure and build
    .\scripts\build-release.ps1 -RunTests    also run the C++ tests (needs the database from reset-demo.ps1)

  It opens the x64 Visual Studio shell by itself if you are not in one.
#>
param([switch]$RunTests)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$backend = Join-Path $root "backend"

if ($env:VSCMD_ARG_TGT_ARCH -ne "x64") {
  Write-Host "Opening the x64 Visual Studio shell ..." -ForegroundColor Cyan
  $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
  if (-not (Test-Path $vswhere)) { Write-Host "Visual Studio Build Tools were not found. Install them first." -ForegroundColor Red; exit 1 }
  $vs = & $vswhere -latest -products * -property installationPath
  $launch = Join-Path $vs "Common7\Tools\Launch-VsDevShell.ps1"
  & $launch -Arch amd64 -HostArch amd64 | Out-Null
  if ($env:VSCMD_ARG_TGT_ARCH -ne "x64") { Write-Host "Could not switch to the x64 shell." -ForegroundColor Red; exit 1 }
}

Set-Location $backend
Write-Host "Configuring (Release) ..." -ForegroundColor Cyan
cmake --preset release
if ($LASTEXITCODE -ne 0) { Write-Host "Configure failed." -ForegroundColor Red; exit 1 }
Write-Host "Building (this takes a few minutes the first time) ..." -ForegroundColor Cyan
cmake --build --preset release
if ($LASTEXITCODE -ne 0) { Write-Host "Build failed." -ForegroundColor Red; exit 1 }

if ($RunTests) {
  Write-Host "Running the tests ..." -ForegroundColor Cyan
  & (Join-Path $backend "build-release\tests\visa_tests.exe") --gtest_brief=1
}

# The API reads config\app.config.json next to the program: copy yours if the Release folder has none.
$releaseConfig = Join-Path $backend "build-release\config\app.config.json"
$debugConfig = Join-Path $backend "build\config\app.config.json"
if ((-not (Test-Path $releaseConfig)) -and (Test-Path $debugConfig)) {
  New-Item -ItemType Directory -Force -Path (Split-Path $releaseConfig) | Out-Null
  Copy-Item $debugConfig $releaseConfig
}
Write-Host ""
Write-Host "Done: backend\build-release\visa_api.exe" -ForegroundColor Green
Write-Host "Start the demo with:  .\scripts\start-demo.ps1 -Release"
