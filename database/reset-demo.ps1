<#
  Resets the VisaBooking demo database: runs schema.sql, then seed.sql.
  Uses System.Data.Odbc, so it needs neither sqlcmd nor extra PowerShell modules.

  Usage:
    .\reset-demo.ps1                              schema + seed
    .\reset-demo.ps1 -SchemaOnly                  schema only (empty tables)
    .\reset-demo.ps1 -Server "localhost\SQLEXPRESS01"
#>
param(
  [string]$Server = "localhost\SQLEXPRESS01",
  [switch]$SchemaOnly
)
$ErrorActionPreference = "Stop"
$here = Split-Path -Parent $MyInvocation.MyCommand.Path

function Invoke-SqlFile {
  param($Connection, [string]$Path)
  Write-Host ("Running " + (Split-Path -Leaf $Path) + " ...") -ForegroundColor Cyan
  $text = [System.IO.File]::ReadAllText($Path, [System.Text.Encoding]::UTF8)
  # Split on lines that contain only GO (the batch separator used by SSMS/sqlcmd).
  $batches = [regex]::Split($text, '(?im)^[ \t]*GO[ \t]*\r?$') | Where-Object { $_.Trim().Length -gt 0 }
  $i = 0
  foreach ($batch in $batches) {
    $i++
    $cmd = $Connection.CreateCommand()
    $cmd.CommandText = $batch
    $cmd.CommandTimeout = 300
    try { [void]$cmd.ExecuteNonQuery() }
    catch {
      Write-Host ("Batch $i failed in " + (Split-Path -Leaf $Path) + ":") -ForegroundColor Red
      Write-Host $_.Exception.Message -ForegroundColor Red
      throw
    }
  }
}

$cs = "Driver={ODBC Driver 18 for SQL Server};Server=$Server;Database=master;Trusted_Connection=Yes;TrustServerCertificate=Yes;"
$conn = New-Object System.Data.Odbc.OdbcConnection($cs)
$conn.Open()
try {
  Invoke-SqlFile $conn (Join-Path $here "schema.sql")
  if (-not $SchemaOnly) { Invoke-SqlFile $conn (Join-Path $here "seed.sql") }

  $cmd = $conn.CreateCommand()
  $cmd.CommandText = "USE VisaBooking; SELECT 'Users', COUNT(*) FROM dbo.Users UNION ALL SELECT 'Visas', COUNT(*) FROM dbo.Visas UNION ALL SELECT 'Centers', COUNT(*) FROM dbo.Centers UNION ALL SELECT 'Slots', COUNT(*) FROM dbo.Slots UNION ALL SELECT 'Bookings', COUNT(*) FROM dbo.Bookings"
  $reader = $cmd.ExecuteReader()
  Write-Host "`nDone. Row counts:" -ForegroundColor Green
  while ($reader.Read()) { Write-Host ("  {0,-10} {1}" -f $reader[0], $reader[1]) }
  $reader.Close()
}
finally {
  $conn.Close()
}
