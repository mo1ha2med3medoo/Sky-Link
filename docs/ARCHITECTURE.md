# SkyLink architecture

## 1. The big picture
```mermaid
flowchart LR
  B["Browser<br/>React + Vite<br/>Arabic / English"] -- "REST + JSON<br/>(token in the Authorization header)" --> A["API<br/>C++17 / Crow"]
  A -- "ODBC (nanodbc)<br/>connection pool" --> D[("SQL Server<br/>VisaBooking")]
  A -- "HTTPS (libcurl)" --> G["Groq<br/>AI models"]
  A -- "HTTP, local" --> O["Ollama<br/>(optional)"]
  A -. "background thread<br/>every 15 min" .-> R["Appointment reminders"]
  R --> D
```
The browser never talks to the database or to an AI service: everything goes through the API, which checks the token and the role on every request.

## 2. Inside the API (`backend/src`)
```mermaid
flowchart TB
  C["controllers/<br/>HTTP: read the request, check the role, write the answer"] --> S["services/<br/>business rules, transactions, notifications"]
  S --> R["repositories/<br/>every SQL statement"]
  R --> DB["db/<br/>connection pool, Unicode-safe text, JSON rows"]
  S --> AL["algorithms/<br/>sorting, searching, graph (hand-written)"]
  S --> AI["ai/<br/>redaction, FAQ, grounding, providers, failover"]
  C --> CO["core/<br/>config, JWT, PBKDF2, validation, rate limiter, logging"]
  S --> CO
```
| Folder | Responsibility |
|---|---|
| `algorithms/` | Merge sort, quick sort, binary / linear / prefix search, Dijkstra, benchmarks. No library code. |
| `ai/` | Personal-data redaction, offline FAQ, catalog grounding, Groq and Ollama providers, circuit-breaker failover. |
| `services/` | Booking, payments, status workflow, notifications, reminders, admin, chat, support. One transaction per business action. |
| `repositories/` | The only place with SQL. Numbers and dates are validated before they enter a statement; text is bound or written as hex (so Arabic is safe). |
| `controllers/` | Thin: parse, authorize, call a service, serialize. Errors become one JSON shape. |
| `core/` | Configuration (file + environment), tokens, password hashing, validation, rate limiting. |

## 3. Booking an appointment
```mermaid
sequenceDiagram
  participant U as Applicant
  participant API
  participant DB as SQL Server
  U->>API: GET /appointments/nearest (visa type, city)
  API->>API: Dijkstra over the centers graph (in memory)
  API->>DB: free slots of the visa type
  API-->>U: nearest centers with a free slot, travel time
  U->>API: POST /bookings (visa, slot, applicant)
  API->>DB: BEGIN
  API->>DB: lock the slot row (UPDLOCK, HOLDLOCK)
  alt a place is free
    API->>DB: insert booking, applicant, history, notification
    API->>DB: COMMIT
    API-->>U: 201 + reference code
  else the slot is full
    API->>DB: ROLLBACK
    API-->>U: 409 SLOT_FULL
  end
```

## 4. Payment and the status workflow
```mermaid
stateDiagram-v2
  [*] --> PaymentPending
  PaymentPending --> Paid: simulated payment succeeds
  Paid --> DocumentsUnderReview
  DocumentsUnderReview --> AdditionalDocumentsRequired
  AdditionalDocumentsRequired --> DocumentsUnderReview
  DocumentsUnderReview --> AppointmentConfirmed
  AppointmentConfirmed --> Approved
  DocumentsUnderReview --> Rejected
  AdditionalDocumentsRequired --> Rejected
  AppointmentConfirmed --> Rejected
  PaymentPending --> Cancelled
  Paid --> Cancelled
  DocumentsUnderReview --> Cancelled
  AdditionalDocumentsRequired --> Cancelled
  AppointmentConfirmed --> Cancelled
  Approved --> [*]
  Rejected --> [*]
  Cancelled --> [*]
```
A change is only accepted if it follows an arrow (`409 INVALID_TRANSITION` otherwise). Every change writes the timeline, a notification and a simulated e-mail, and cancelling frees the slot. A failed payment keeps the booking in `PaymentPending`; two simultaneous payments for one booking: one wins, the other gets `ALREADY_PAID`.

## 5. The AI assistant
```mermaid
flowchart TD
  Q["Question"] --> L{"rate limit"}
  L -- "over" --> E429["429 + Retry-After"]
  L -- "ok" --> T{"booking reference<br/>in the question?"}
  T -- "yes" --> TR["answer from public tracking data<br/>(no AI)"]
  T -- "no" --> H{"asks for a person?"}
  H -- "yes" --> HB["offer the Talk-to-a-human button<br/>(no AI)"]
  H -- "no" --> RD["remove personal data"]
  RD --> GR["add real catalog facts<br/>(fees, times, centers)"]
  GR --> CH["try Groq models in order, then Ollama<br/>(circuit breaker, 45 s budget)"]
  CH -- "an answer" --> OUT["clean the answer"]
  CH -- "all failed" --> FAQ["offline FAQ (17 topics, ar + en)"]
```

## 6. Human support
```mermaid
sequenceDiagram
  participant U as Applicant
  participant API
  participant A as Agent
  U->>API: POST /support/conversations (chat history copied)
  API-->>U: queue position
  A->>API: GET /support/inbox (every 5 s)
  A->>API: POST .../claim
  API->>API: lock the conversation: exactly one agent wins
  API-->>U: notification "an agent joined"
  loop until closed
    U->>API: messages (poll every 3 s)
    A->>API: messages (poll every 3 s)
  end
  U->>API: close with a rating
```
Polling was chosen over WebSockets: it works through any proxy, needs no extra server code, and a 3-4 second delay is fine for a help desk. The cost is more requests; it is the first thing to replace if traffic grows.

## 7. Data model (22 tables)
| Group | Tables |
|---|---|
| People | `Users`, `AgentAvailability` |
| Catalog | `Countries`, `VisaTypes`, `Visas`, `RequiredDocuments` |
| Places and graph | `Cities`, `Centers`, `CenterVisaServices`, `CenterConnections` |
| Booking | `Slots`, `Bookings`, `Applicants`, `UploadedDocuments`, `StatusHistory` |
| Money and messages | `Payments`, `Notifications`, `EmailOutbox` |
| Support | `ChatSessions`, `ChatMessages`, `SupportTickets` |
| Operations | `AuditLog` |
Full diagram: `docs/ER-diagram.md`.

## 8. Concurrency decisions
| Situation | Solution |
|---|---|
| Two applicants take the last place of a slot | One transaction locks the slot row; the second sees it full. Tests: `BookingConcurrency`. |
| Two payments for one booking | The booking row is locked; one succeeds, one gets `ALREADY_PAID`. |
| Two agents take the same chat | The conversation row is locked; one wins, one gets `ALREADY_CLAIMED`. |
| An admin change must not be half-saved | Every admin write and its audit-log row share one transaction. |

## 9. Security
* Passwords: PBKDF2-SHA256, 120,000 iterations, random salt. Login tokens: HS256 JWT with an expiry; the role is checked on the server for every request.
* Input: every field is validated (length, format, range); SQL values are bound or hex-encoded; JSON bodies are limited to 256 KB (`413 PAYLOAD_TOO_LARGE`).
* Abuse: login attempts, chat messages and support messages are rate limited.
* Privacy: card numbers are never stored (last 4 digits only); personal details are removed from AI requests; keys are read from the environment only and never logged.
* Browser: answers carry `nosniff`, `no-store`, `X-Frame-Options: DENY`; the front-end renders all user text as text (never HTML); CSV exports neutralise spreadsheet formulas.
* Accountability: an audit log records who changed what (before and after) in the admin panel.
* Known trade-off: the token is kept in `localStorage`, so a script injected into the page could read it. React escapes everything it renders and no user HTML is ever inserted, which is why this was accepted for the prototype; a production system would use an HttpOnly cookie.

## 10. Choices and limits
* The database connection uses Windows authentication (`reset-demo.ps1` too). SQL logins would need a small change.
* Time slots are plain dates and times in one time zone (the demo is built for one country).
* Fees are shown in the visa's currency; the dashboard adds them as if they were one currency (all demo fees are USD).
