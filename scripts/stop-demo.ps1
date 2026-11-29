<# Stops what start-demo.ps1 started (the API and the web site, with their child processes). #>
$pidFile = Join-Path $PSScriptRoot ".demo-pids.json"
function Stop-Tree([int]$id) {
  if ($id -le 0) { return }
  if (Get-Process -Id $id -ErrorAction SilentlyContinue) {
    & taskkill.exe /PID $id /T /F 2>&1 | Out-Null
    Write-Host "Stopped process $id"
  }
}
if (Test-Path $pidFile) {
  $p = Get-Content $pidFile -Raw | ConvertFrom-Json
  if ($p.api) { Stop-Tree ([int]$p.api) }
  if ($p.web) { Stop-Tree ([int]$p.web) }
  Remove-Item $pidFile -ErrorAction SilentlyContinue
}
# an API started by hand (or reused) is stopped by name
Get-Process -Name visa_api -ErrorAction SilentlyContinue | ForEach-Object { Stop-Tree $_.Id }
Write-Host "SkyLink is stopped." -ForegroundColor Green
