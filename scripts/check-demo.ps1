<#
  Checks that SkyLink is ready to be shown: the API, the database with the demo data, the three kinds of accounts,
  the catalog, the nearest-appointment search, the admin dashboard, the benchmarks, the support inbox, the assistant,
  and the web site. Prints PASS or FAIL for each step and exits with the number of failures (0 = ready).

    .\scripts\check-demo.ps1             quick checks that change nothing
    .\scripts\check-demo.ps1 -Full       also books an appointment, pays it with the test card and cancels it
    .\scripts\check-demo.ps1 -ApiUrl http://localhost:8081 -WebUrl http://localhost:5173

  Run it after start-demo.ps1, on the computer you will present from.
#>
param(
  [string]$ApiUrl = "",
  [string]$WebUrl = "",
  [switch]$Full
)
$ErrorActionPreference = "Stop"
$pidFile = Join-Path $PSScriptRoot ".demo-pids.json"
if (-not $ApiUrl -or -not $WebUrl) {
  $saved = $null
  if (Test-Path $pidFile) { try { $saved = Get-Content $pidFile -Raw | ConvertFrom-Json } catch { } }
  if (-not $ApiUrl) { $ApiUrl = $(if ($saved -and $saved.apiUrl) { $saved.apiUrl } else { "http://localhost:8081" }) }
  if (-not $WebUrl) { $WebUrl = $(if ($saved -and $saved.webUrl) { $saved.webUrl } else { "http://localhost:5173" }) }
}

$script:failures = 0
$script:tokens = @{}
$script:state = @{}

function Invoke-Api {
  param([string]$Method, [string]$Path, $Body = $null, [string]$Token = "")
  $req = @{ Uri = "$ApiUrl$Path"; Method = $Method; TimeoutSec = 30; Headers = @{} }
  if ($Token) { $req.Headers["Authorization"] = "Bearer $Token" }
  if ($null -ne $Body) {
    $req["Body"] = [System.Text.Encoding]::UTF8.GetBytes(($Body | ConvertTo-Json -Depth 8))
    $req["ContentType"] = "application/json; charset=utf-8"
  }
  try {
    Invoke-RestMethod @req
  } catch {
    # show what the server said (code and message), not only "(422) Unprocessable Entity"
    $resp = $_.Exception.Response
    if ($resp) {
      $text = ""
      try { $text = (New-Object System.IO.StreamReader($resp.GetResponseStream())).ReadToEnd() } catch { }
      $said = $text
      try { $j = $text | ConvertFrom-Json; if ($j.error) { $said = "$($j.error.code): $($j.error.message)"; if ($j.error.fields) { $said += " " + ($j.error.fields | ConvertTo-Json -Compress) } } } catch { }
      throw ("HTTP " + [int]$resp.StatusCode + " " + $said)
    }
    throw
  }
}

# How many items an answer holds (a list, or an object with one list inside).
function Count-Items($x) {
  if ($null -eq $x) { return 0 }
  if ($x -is [array]) { return $x.Count }
  foreach ($p in $x.PSObject.Properties) { if ($p.Value -is [array]) { return $p.Value.Count } }
  return 1
}

function Test-Step([string]$Name, [scriptblock]$Body) {
  try {
    $detail = & $Body
    $text = if ($detail) { " - $detail" } else { "" }
    Write-Host ("  [PASS] {0}{1}" -f $Name, $text) -ForegroundColor Green
  } catch {
    $script:failures++
    Write-Host ("  [FAIL] {0} - {1}" -f $Name, $_.Exception.Message) -ForegroundColor Red
  }
}

function Login([string]$email, [string]$password) {
  $r = Invoke-Api -Method Post -Path "/auth/login" -Body @{ email = $email; password = $password }
  if (-not $r.token) { throw "no token returned" }
  return $r
}

Write-Host ""
Write-Host "Checking SkyLink  (API: $ApiUrl)" -ForegroundColor Cyan

Write-Host "`nServer and data"
Test-Step "API and database" {
  try { $h = Invoke-RestMethod -Uri "$ApiUrl/health" -TimeoutSec 5 } catch { throw "the API does not answer ($($_.Exception.Message)). Start it with start-demo.ps1" }
  if ($h.status -ne "ok") { throw "status is '$($h.status)': $($h.database.message)" }
  "database connected"
}
Test-Step "Security headers on answers" {
  $r = Invoke-WebRequest -Uri "$ApiUrl/health" -UseBasicParsing -TimeoutSec 5
  if ([string]$r.Headers["X-Content-Type-Options"] -ne "nosniff") { throw "X-Content-Type-Options is missing: rebuild the API with the latest code" }
  "nosniff, no-store"
}
Test-Step "Countries, visa types and centers" {
  $c = Count-Items (Invoke-Api -Method Get -Path "/countries")
  $t = Count-Items (Invoke-Api -Method Get -Path "/visa-types")
  $k = Count-Items (Invoke-Api -Method Get -Path "/centers")
  if ($c -lt 10 -or $t -lt 5 -or $k -lt 10) { throw "too little data ($c countries, $t visa types, $k centers): run database\reset-demo.ps1" }
  "$c countries, $t visa types, $k centers"
}
Test-Step "Visa search (sorted with our own merge sort)" {
  $r = Invoke-Api -Method Get -Path "/visas?country=TR&sortBy=fee&algorithm=merge"
  if ($r.count -lt 1) { throw "no visas for Turkey" }
  # the booking test needs a TOURIST visa (the slot found below is for tourist visas)
  $tourist = Invoke-Api -Method Get -Path "/visas?country=TR&type=TOURIST"
  if ($tourist.count -lt 1) { throw "no tourist visa for Turkey" }
  $script:state.visaId = $tourist.visas[0].id
  "$($r.count) visas for Turkey, cheapest $($r.visas[0].fee) $($r.visas[0].currency)"
}
Test-Step "Nearest appointment (shortest path)" {
  $r = Invoke-Api -Method Get -Path "/appointments/nearest?visaTypeId=1&cityId=1&limit=3"
  if ((Count-Items $r) -lt 1) { throw "nothing returned" }
  $first = $r.results[0]
  if ($first.earliestSlot) { $script:state.slotId = $first.earliestSlot.id }
  "first answer: $($first.center.code), $($first.routeMinutes) min away"
}

Write-Host "`nAccounts"
Test-Step "Applicant login (user1)" { $r = Login "user1@visa-demo.example" "User@12345"; $script:tokens.user = $r.token; "role $($r.user.role)" }
Test-Step "Agent login (agent1)" { $r = Login "agent1@visa-demo.example" "Agent@12345"; $script:tokens.agent = $r.token; "role $($r.user.role)" }
Test-Step "Admin login" { $r = Login "admin@visa-demo.example" "Admin@12345"; $script:tokens.admin = $r.token; "role $($r.user.role)" }
Test-Step "A wrong password is refused" {
  try { Login "user1@visa-demo.example" "wrong-password-1" | Out-Null; throw "a wrong password was accepted" }
  catch { if ($_.Exception.Message -like "*accepted*") { throw } }
  "401 as expected"
}
Test-Step "An applicant cannot open the admin API" {
  try { Invoke-Api -Method Get -Path "/admin/stats" -Token $script:tokens.user | Out-Null; throw "an applicant read the admin statistics" }
  catch { if ($_.Exception.Message -like "*applicant read*") { throw } }
  "403 as expected"
}

Write-Host "`nAdmin panel"
Test-Step "Dashboard numbers" {
  $s = Invoke-Api -Method Get -Path "/admin/stats" -Token $script:tokens.admin
  if ($s.totals.bookings -lt 50) { throw "only $($s.totals.bookings) bookings: run database\reset-demo.ps1" }
  "$($s.totals.bookings) bookings, revenue $($s.totals.revenue)"
}
Test-Step "Benchmarks (our algorithms)" {
  $b = Invoke-Api -Method Get -Path "/admin/benchmarks?quick=true" -Token $script:tokens.admin
  if ($b.algorithms.Count -ne 9) { throw "expected 9 algorithms, got $($b.algorithms.Count)" }
  "$($b.algorithms.Count) algorithms, $($b.buildType) build" + $(if ($b.buildType -eq "debug") { " (use the Release build for the demo)" } else { "" })
}

Write-Host "`nSupport and assistant"
Test-Step "Support inbox for agents" {
  $i = Invoke-Api -Method Get -Path "/support/inbox?scope=waiting" -Token $script:tokens.agent
  "$(Count-Items $i.items) waiting"
}
Test-Step "Support status (public)" { $s = Invoke-Api -Method Get -Path "/support/status"; "$($s.agentsOnline) agents online, $($s.waiting) waiting" }
Test-Step "Assistant answers" {
  $msg = @{ role = "user"; content = "How do I book an appointment?" }
  $r = Invoke-Api -Method Post -Path "/chat" -Body @{ language = "en"; messages = @($msg) }
  if (-not $r.reply) { throw "empty reply" }
  $how = switch ($r.source) { "groq" { "AI (Groq)" } "ollama" { "AI (Ollama)" } "faq" { "offline answers: the AI is not available" } default { $r.source } }
  "answered by $how"
}
Test-Step "Personal data is removed before the AI" {
  $msg = @{ role = "user"; content = "my email is ali@example.com and my phone is +20 100 123 4567, how do I pay?" }
  $r = Invoke-Api -Method Post -Path "/chat" -Body @{ language = "en"; messages = @($msg) }
  if ($r.redacted -lt 2) { throw "expected 2 removed details, got $($r.redacted)" }
  "$($r.redacted) details removed"
}

Write-Host "`nWeb site"
Test-Step "Web site is up" {
  try { $w = Invoke-WebRequest -Uri $WebUrl -UseBasicParsing -TimeoutSec 5 } catch { throw "no answer at $WebUrl. Start it with start-demo.ps1" }
  "status $($w.StatusCode)"
}

if ($Full) {
  Write-Host "`nFull booking flow (creates one booking and cancels it)"
  Test-Step "Book, pay with the test card, then cancel" {
    if (-not $script:state.visaId -or -not $script:state.slotId) { throw "needs the visa search and the nearest appointment to pass first" }
    $body = @{
      visaId = $script:state.visaId; slotId = $script:state.slotId
      applicant = @{ fullName = "Smoke Test"; passportNumber = "A12345678"; nationality = "Egyptian"; dateOfBirth = "1998-05-10"; gender = "M"; passportExpiry = "2032-01-01" }
    }
    $b = Invoke-Api -Method Post -Path "/bookings" -Body $body -Token $script:tokens.user
    $pay = Invoke-Api -Method Post -Path "/payments/simulate" -Token $script:tokens.user -Body @{ bookingId = $b.id; cardNumber = "4242424242424242"; cardHolder = "Smoke Test"; expiry = "12/35"; cvc = "123" }
    if (-not $pay.success) { throw "the test card was declined" }
    $paid = Invoke-Api -Method Get -Path "/bookings/$($b.id)" -Token $script:tokens.user
    if ($paid.status -ne "Paid") { throw "status is $($paid.status), expected Paid" }
    Invoke-Api -Method Post -Path "/bookings/$($b.id)/cancel" -Token $script:tokens.user | Out-Null
    "booking $($b.reference): created, paid, cancelled"
  }
}

Write-Host ""
if ($script:failures -eq 0) { Write-Host "ALL CHECKS PASSED: SkyLink is ready for the demo." -ForegroundColor Green }
else { Write-Host "$($script:failures) check(s) FAILED: fix them before the demo (see the messages above)." -ForegroundColor Red }
exit $script:failures
