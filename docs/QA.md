# Quality assurance

## 1. Automated tests
| Suite | Count | What it covers | How to run |
|---|---|---|---|
| C++ unit tests (no database) | about 130 | algorithms (sorting, searching, graph, text), passwords and tokens, status rules, card validation, CSV export, slot generation, AI privacy redaction, FAQ, failover chain, support rules | `backend\build\tests\visa_tests.exe` |
| C++ integration tests (database) | about 44 | booking and double booking, payments and concurrent payments, notifications and reminders, the admin API, the assistant with a pretend network, human support (claim races, permissions) | same command; needs `database\reset-demo.ps1` first |
| Front-end unit tests | 46 | helpers for cards, notifications, charts, chat, support, roles | `cd frontend; npm.cmd test` |
| Smoke test of a running system | about 20 steps | health, data, three logins, wrong password, forbidden admin access, dashboard, benchmarks, support, assistant, privacy, web site; `-Full` also books, pays and cancels | `.\scripts\check-demo.ps1 [-Full]` |

Integration tests create their own temporary data and remove it; they are skipped (not failed) when the database cannot be reached.

## 2. Manual test matrix (before a release)
Mark each line on the computer you will present from.

| Area | Check | Expected |
|---|---|---|
| Search | Search "turkey" and "تركيا"; sort by fee with merge and quick sort | Same results in both sorts; Arabic works with or without hamza |
| Nearest | Cairo + tourist visa | First answer is not a Cairo or Giza center (their slots are full the first 7 days) |
| Booking | Book as `user1`; try the same slot with a second browser | Only one booking when the slot has one place |
| Payment | `4000 0000 0000 0002` then `4242 4242 4242 4242` | Declined with a reason, then paid and a receipt |
| Notifications | After booking and paying | Bell count increases; clicking opens the booking |
| Workflow | As admin move a paid booking forward; try an impossible step | Applicant notified; impossible step refused |
| Assistant | Fee question, a message with phone and e-mail, a booking reference | Real fee; note "personal details removed"; local status answer |
| Failover | Disconnect the internet, ask again | Answer marked offline; "Talk to a human" offered |
| Support | Escalate as `user1`, claim as `agent1`, chat, close with a rating | Messages arrive within seconds; rating visible to the agent |
| Admin | Change a visa fee; add a road; create slots; create an agent | Visible to applicants at once; every change in the audit log |
| Permissions | Open `/admin` as an applicant; `/agent` as an applicant | "Administrators only" / "Support team only" |
| Languages | Switch Arabic / English on every main page | Layout flips; no raw keys (like `admin.title`) on screen |
| Responsive | Phone width (360 px): landing, search, booking, chat, admin tabs | No horizontal scroll; chat window fits |
| Keyboard | Tab through the landing page; open the chat with the keyboard; Esc closes it | Visible focus; "Skip to content" appears first |
| Dark mode | Toggle the theme on landing, booking, admin dashboard | Text readable; charts readable |
| Print | Print a confirmation and a receipt | Navigation and chat hidden |

## 3. Resilience checks
| Fault | How to cause it | Expected |
|---|---|---|
| Database down | Stop SQL Server | `/health` answers 503; pages show a retry message; no crash |
| AI down | No `GROQ_API_KEY`, no Ollama | Offline answers; the server log says which providers are ready |
| AI rate limited | Ask many questions fast | The next model or provider answers; the paused one is skipped for a while |
| Too many messages | More than 12 chat messages in 10 minutes as a visitor | 429 with a clear message |
| Wrong data | Send a bad body with `docs/api.http` | 400 with the fields that are wrong; never a stack trace |

## 4. Release checklist
- [ ] All C++ tests pass on a fresh `reset-demo.ps1`; front-end tests pass.
- [ ] `check-demo.ps1 -Full` prints ALL CHECKS PASSED.
- [ ] The Release build is used (`start-demo.ps1 -Release`); the Benchmarks page shows no yellow warning.
- [ ] `GROQ_API_KEY` is set in the window that starts the API, and not written in any file.
- [ ] `git status` shows no `.env`, no key and no build folder.
- [ ] Data was reset on the day of the demo.

## 5. Known limitations
No load test; no automated browser test (the front-end is checked by unit tests and by the manual matrix above); payments and embassies are simulated; the AI free tier has rate limits.
