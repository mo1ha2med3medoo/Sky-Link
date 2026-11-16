# Database (SQL Server)

Instance: `localhost\SQLEXPRESS01`, database: `VisaBooking`.

## Files
| File | Purpose |
|---|---|
| `schema.sql` | Creates the database if missing, then drops and recreates all 22 tables with keys, constraints and indexes. Wipes data. |
| `seed.sql` | Clears the tables and loads the demo data. Re-runnable. |
| `reset-demo.ps1` | Runs `schema.sql` then `seed.sql` (no sqlcmd needed, uses ODBC). Used later by the admin "reset demo" button. |
| `verify.sql` | Verification queries (row counts, joins, integrity checks, graph, nearest-slot preview). |

## Run it (Developer PowerShell or normal PowerShell)
```powershell
Set-ExecutionPolicy -Scope Process -ExecutionPolicy Bypass
cd C:\project\visa-booking\database
.\reset-demo.ps1
```
Run it twice in a row to confirm it is repeatable. Then open `verify.sql` in SSMS and run it.
Use `.\reset-demo.ps1 -SchemaOnly` for empty tables.

## What the seed contains
- 12 cities (9 Egyptian, Dubai, Riyadh, Istanbul), 15 application centers.
- Center graph: 24 undirected edges (travel minutes), connected. Arish only links to Cairo and Mansoura, Aswan only to Luxor, and the three international centers connect through Cairo and each other.
- 20 destination countries, 9 visa types, 120 visas with fee and processing time; Umrah and Hajj only for Saudi Arabia.
- About 3 required documents plus 3 common ones per visa (English and Arabic names).
- Slots from 14 days ago to 60 days ahead, Sunday to Thursday, 09:00, 11:00, 13:00. The next 7 days of Tourist slots at the four Cairo/Giza centers are full, so the nearest-appointment search has to look farther away.
- 50 bookings covering all 9 statuses, with applicants, payments (one failed), uploaded-document records, status history and notifications.
- Chat and support tables are created but empty (Tasks 8 and 9 fill them).

## Demo logins (fake, local demo only)
| Role | Email | Password |
|---|---|---|
| Admin | admin@visa-demo.example | Admin@12345 |
| Agent | agent1@visa-demo.example | Agent@12345 |
| Agent | agent2@visa-demo.example | Agent@12345 |
| User (Cairo) | user1@visa-demo.example | User@12345 |
| User (Alexandria) | user2@visa-demo.example | User@12345 |
| User (Luxor) | user3@visa-demo.example | User@12345 |

## Password hash format (the API in Task 4 must use the same)
`pbkdf2$sha256$<iterations>$<saltHex>$<hashHex>` using PBKDF2-HMAC-SHA256, 120000 iterations,
16-byte salt, 32-byte hash (OpenSSL `PKCS5_PBKDF2_HMAC`). Compare hashes in constant time.

## Point the API at the new database
After the scripts succeed, change `Database=master` to `Database=VisaBooking` in
`backend\config\app.config.json` and in `backend\build\config\app.config.json`, then restart `visa_api.exe`.
`GET /health` then reports `VisaBooking` in `database.message`.

## Task 6 changes (payments, workflow, notifications)
- `Payments.FailureReason` (new column): why a simulated payment was declined.
- `Notifications.Title` now holds the **event key** (`payment.success`, `status.Paid`, `reminder.appointment`...) and `Notifications.Body` its **parameters as JSON**; the front-end turns them into text in the user's language.
- `EmailOutbox` receives one simulated e-mail per notification (already marked `Sent`; nothing leaves the server).

Apply the changes with **either**
1. `.\reset-demo.ps1` (recreates everything with fresh demo data - simplest), **or**
2. `migrations/002_task6.sql` in SSMS (keeps your current data).
