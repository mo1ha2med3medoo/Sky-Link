<#
  Starts SkyLink for a demo with one command: the API (in its own window), the web site (in its own window)
  and the browser.

    .\scripts\start-demo.ps1             use the Debug build   (backend\build)
    .\scripts\start-demo.ps1 -Release    use the Release build (backend\build-release): faster, real benchmark numbers
    .\scripts\start-demo.ps1 -NoBrowser  do not open the browser

  Before running (optional): set the key of the AI service in this same window
    $env:GROQ_API_KEY = "your key"
  Without it the assistant answers with Ollama (if it is running) or the built-in offline answers.

  Stop everything with  .\scripts\stop-demo.ps1
#>
param(
  [switch]$Release,
  [switch]$NoBrowser,
  [int]$WebPort = 5173
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$backend = Join-Path $root "backend"
$frontend = Join-Path $root "frontend"
$buildName = if ($Release) { "build-release" } else { "build" }
$buildDir = Join-Path $backend $buildName
$exe = Join-Path $buildDir "visa_api.exe"
$pidFile = Join-Path $PSScriptRoot ".demo-pids.json"

function Step([string]$text) { Write-Host ""; Write-Host "== $text" -ForegroundColor Cyan }
function Stop-Here([string]$text) { Write-Host "ERROR: $text" -ForegroundColor Red; exit 1 }

Step "Checking what is needed"
if (-not (Test-Path $exe)) {
  if ($Release) { Stop-Here "The Release build was not found ($exe). Build it first:  .\scripts\build-release.ps1" }
  Stop-Here "The API was not found ($exe). Build it first (x64 Developer PowerShell):  cd backend; cmake --build --preset default"
}
if (-not (Get-Command npm.cmd -ErrorAction SilentlyContinue)) { Stop-Here "Node.js (npm) is not installed or not in PATH." }

# The port comes from the config file next to the program.
$port = 8081
$configPath = Join-Path $buildDir "config\app.config.json"
if (-not (Test-Path $configPath)) { $configPath = Join-Path $backend "config\app.config.json" }
if (Test-Path $configPath) {
  try { $cfg = Get-Content $configPath -Raw | ConvertFrom-Json; if ($cfg.port) { $port = [int]$cfg.port } } catch { Write-Host "Could not read the port from $configPath, using $port" -ForegroundColor Yellow }
}
$apiUrl = "http://localhost:$port"
Write-Host "API: $apiUrl   Web: http://localhost:$WebPort   Build: $buildName"

Step "Starting the API"
$apiPid = $null
$listener = Get-NetTCPConnection -State Listen -LocalPort $port -ErrorAction SilentlyContinue | Select-Object -First 1
if ($listener) {
  $owner = Get-Process -Id $listener.OwningProcess -ErrorAction SilentlyContinue
  if ($owner -and $owner.ProcessName -eq "visa_api") { Write-Host "The API is already running (process $($owner.Id)): reusing it." -ForegroundColor Yellow }
  else { Stop-Here "Port $port is used by '$($owner.ProcessName)'. Close it, or change the port in $configPath." }
} else {
  $api = Start-Process -FilePath $exe -WorkingDirectory $buildDir -PassThru
  $apiPid = $api.Id
  Write-Host "API started (process $apiPid)."
}

$ready = $false
$healthText = ""
for ($i = 0; $i -lt 40; $i++) {
  try {
    $h = Invoke-RestMethod -Uri "$apiUrl/health" -TimeoutSec 2
    $ready = $true
    $healthText = "database: " + $h.database.message
    break
  } catch {
    if ($_.Exception.Response) { $ready = $true; $healthText = "the API answers but the database is NOT reachable: start SQL Server and run database\reset-demo.ps1"; break }
    Start-Sleep -Milliseconds 750
  }
}
if (-not $ready) { Stop-Here "The API did not answer within 30 seconds. Look at its window for the reason." }
Write-Host $healthText -ForegroundColor $(if ($healthText -like "*NOT*") { "Yellow" } else { "Green" })

Step "Starting the web site"
$envFile = Join-Path $frontend ".env"
$want = "VITE_API_URL=$apiUrl"
if (Test-Path $envFile) {
  $lines = @(Get-Content $envFile)
  if ($lines -contains $want) { }
  elseif ($lines | Where-Object { $_ -like "VITE_API_URL=*" }) { $lines = $lines | ForEach-Object { if ($_ -like "VITE_API_URL=*") { $want } else { $_ } }; Set-Content -Path $envFile -Value $lines }
  else { Add-Content -Path $envFile -Value $want }
} else { Set-Content -Path $envFile -Value $want }
if (-not (Test-Path (Join-Path $frontend "node_modules"))) {
  Write-Host "Installing the web packages (first time only) ..."
  Push-Location $frontend; & npm.cmd install; Pop-Location
}
$webPid = $null
$webListener = Get-NetTCPConnection -State Listen -LocalPort $WebPort -ErrorAction SilentlyContinue | Select-Object -First 1
if ($webListener) {
  Write-Host "Something already listens on port ${WebPort}: assuming it is the SkyLink web site." -ForegroundColor Yellow
} else {
  $web = Start-Process -FilePath "npm.cmd" -ArgumentList @("run", "dev", "--", "--port", "$WebPort", "--strictPort") -WorkingDirectory $frontend -PassThru
  $webPid = $web.Id
  $up = $false
  for ($i = 0; $i -lt 40; $i++) {
    try { Invoke-WebRequest -Uri "http://localhost:$WebPort" -UseBasicParsing -TimeoutSec 2 | Out-Null; $up = $true; break } catch { Start-Sleep -Milliseconds 750 }
  }
  if (-not $up) { Stop-Here "The web site did not start within 30 seconds. Look at its window for the reason." }
}

@{ api = $apiPid; web = $webPid; apiUrl = $apiUrl; webUrl = "http://localhost:$WebPort" } | ConvertTo-Json | Set-Content -Path $pidFile
if (-not $NoBrowser) { Start-Process "http://localhost:$WebPort" }

Step "SkyLink is running"
Write-Host "  Web site : http://localhost:$WebPort"
Write-Host "  API      : $apiUrl"
Write-Host ""
Write-Host "  Accounts (password in brackets)"
Write-Host "    Applicant : user1@visa-demo.example  (User@12345)"
Write-Host "    Agent     : agent1@visa-demo.example (Agent@12345)"
Write-Host "    Admin     : admin@visa-demo.example  (Admin@12345)"
Write-Host ""
if (-not $env:GROQ_API_KEY) { Write-Host "  GROQ_API_KEY is not set: the assistant uses Ollama or the offline answers." -ForegroundColor Yellow }
if (-not $Release) { Write-Host "  Tip: for the benchmarks page use a Release build (.\scripts\build-release.ps1, then start-demo.ps1 -Release)." -ForegroundColor Yellow }
Write-Host "  Check everything before the demo:  .\scripts\check-demo.ps1"
Write-Host "  Stop everything:                   .\scripts\stop-demo.ps1"
