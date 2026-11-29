# SkyLink

SkyLink is a web application for **booking visa appointments**. An applicant searches for a visa, the system finds the **nearest application center that still has a free slot**, the applicant books, pays (simulated), tracks the application and can ask an **AI assistant** or a **human support agent** for help. Administrators manage the catalog, the centers and the road network between them, review applications and watch live statistics.

> **This is a university project and a working prototype.** Payments, e-mails and any connection to embassies are **simulated**: no real money is charged and no real visa is issued.

| | |
|---|---|
| Back-end | C++17 REST API ([Crow](https://crowcpp.org/)), hand-written algorithms, OpenSSL, libcurl, nanodbc |
| Database | SQL Server (Express is enough), 22 tables, scripts in `database/` |
| Front-end | React 18, Vite, Tailwind CSS, Recharts, Arabic (right-to-left) and English |
| AI assistant | Groq models (free tier), then Ollama on the same computer, then built-in offline answers |

## What it does
* **Visa search** with fees, processing times and required documents; sorted and searched with our own algorithms.
* **Nearest appointment**: Dijkstra over the road network between centers, returning the closest center with a free slot.
* **Booking** with a confirmation page and QR code; **no double booking** (database transaction with row locks).
* **Simulated payment** with test cards, receipt, notifications (bell) and reminders 24 hours before the appointment.
* **Status workflow** (payment, document review, confirmation, decision) with a timeline and a note for the applicant.
* **AI assistant** that answers from the real catalog, removes personal data before anything leaves the server, and never goes silent (failover chain).
* **Human support**: live chat with an agent, queue, internal notes, rating.
* **Admin panel**: dashboard with charts, applications, visas, countries, centers and road graph editor, appointment generator, users and agents, audit log, algorithm benchmarks, CSV export.

## Run it (Windows)
Requirements: Windows 10/11, SQL Server (Express) with ODBC Driver 18, Visual Studio Build Tools (C++), CMake, Ninja, vcpkg, Node.js 20+.

```powershell
Set-ExecutionPolicy -Scope Process -ExecutionPolicy Bypass
.\database\reset-demo.ps1            # creates the VisaBooking database with demo data
.\scripts\build-release.ps1          # builds the API (Release)
$env:GROQ_API_KEY = "your key"       # optional, see .env.example
.\scripts\start-demo.ps1 -Release    # starts the API and the web site and opens the browser
.\scripts\check-demo.ps1             # checks that everything works
```
Stop with `.\scripts\stop-demo.ps1`. The presentation script is in [DEMO.md](DEMO.md).

Demo accounts: applicant `user1@visa-demo.example` / `User@12345`, agent `agent1@visa-demo.example` / `Agent@12345`, admin `admin@visa-demo.example` / `Admin@12345`.

## The algorithms (all written by hand, `backend/src/algorithms/`)
| Algorithm | File | Where it is used |
|---|---|---|
| Merge sort, Quick sort | `sorting.hpp` | visa search order, admin applications table |
| Binary search, linear search | `searching.hpp` | lookups in sorted lists, benchmarks |
| Prefix index (Arabic-aware) | `searching.hpp` | country and visa search, admin search box |
| Dijkstra, nearest-with-predicate | `graph.hpp` | nearest appointment, connectivity check in the road editor |
| Benchmarks | `benchmark.hpp` | admin page "Benchmarks" (log-scale charts) |

## Tests
* **C++ (174 tests):** algorithms, security, workflows, payments, support rules, AI privacy, and database integration tests (double booking, concurrent payments, concurrent claims). Run `backend\build\tests\visa_tests.exe` (needs the demo database).
* **Front-end (46 tests):** `cd frontend; npm.cmd test`.
* **Smoke test of a running system:** `.\scripts\check-demo.ps1 [-Full]`.

## Documentation
| File | Content |
|---|---|
| [DEMO.md](DEMO.md) | Presentation script, accounts, questions and answers, plan B |
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | Components, flows, data model, concurrency, security |
| [docs/API.md](docs/API.md) | Every endpoint (with `docs/api.http` and a Postman collection) |
| [docs/AI.md](docs/AI.md) | The assistant: privacy, failover, setup |
| [docs/SUPPORT.md](docs/SUPPORT.md) | Human support rules |
| [docs/FRONTEND.md](docs/FRONTEND.md) | Pages and routes |
| [docs/QA.md](docs/QA.md) | Test inventory, manual test matrix, release checklist |
| [docs/algorithms.md](docs/algorithms.md) | The algorithms, with complexity |
| [database/README.md](database/README.md) | Database scripts |

## Known limitations
No load test has been run. Payments and embassy connections are simulated. Document upload is not built (the tables exist). The Debug build is slow: use the Release build for demos and benchmarks. The AI free tier has rate limits (the failover chain handles them).
