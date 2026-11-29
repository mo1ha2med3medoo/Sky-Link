# Visa Booking API

Base URL (local): `http://localhost:8081`. All bodies are JSON (UTF-8, Arabic supported). Field names are camelCase.
The examples show the shape of each response; ids and dates depend on your data.

## Conventions
- **Auth:** send `Authorization: Bearer <token>` (token from login/register, valid 60 minutes by default).
- **Errors** always look like this, with the HTTP status code that matches:
  ```json
  { "error": { "code": "VALIDATION_ERROR", "message": "One or more fields are invalid",
               "details": [ { "field": "email", "message": "A valid e-mail address is required" } ] } }
  ```
  `details` appears only for validation errors.
- **Common codes:** 400 `VALIDATION_ERROR` / `INVALID_JSON`, 401 `UNAUTHORIZED` / `INVALID_CREDENTIALS`,
  403 `FORBIDDEN`, 404 `*_NOT_FOUND`, 409 `EMAIL_TAKEN` / `SLOT_FULL` / `INVALID_STATUS`,
  422 `SLOT_IN_PAST` / `SLOT_VISA_MISMATCH`, 429 `RATE_LIMITED` (with a `Retry-After` header), 500 `INTERNAL_ERROR`.
- **Dates** are `YYYY-MM-DD`, times `HH:MM` (server local time), timestamps ISO-8601 UTC (`...Z`).

## Health
`GET /health` -> `200 { "status": "ok", "service": "visa-booking-api", "database": { "connected": true, "message": "..." } }`
(`503` with `"status": "degraded"` when the database is unreachable.)

## Authentication
### `POST /auth/register`
```json
{ "fullName": "Mona Ali", "email": "mona@example.com", "password": "Secret123", "phone": "+20 100 123 4567",
  "gender": "F", "cityId": 1, "language": "ar" }
```
Only `fullName`, `email`, `password` are required. Password: 8-128 characters with a letter and a digit.
`201` -> `{ "user": { "id": 7, "fullName": "...", "email": "...", "role": "User", ... }, "token": "<jwt>", "tokenType": "Bearer", "expiresInSeconds": 3600 }`.
`409 EMAIL_TAKEN` if the e-mail exists. Limited to 10 registrations per hour per IP.

### `POST /auth/login`
`{ "email": "user1@visa-demo.example", "password": "User@12345" }` -> `200` same shape as register.
Wrong e-mail or password -> `401 INVALID_CREDENTIALS` (same message for both). After 5 failed attempts for the same
IP + e-mail within 15 minutes -> `429 RATE_LIMITED`.

### `GET /auth/me` (auth)
`200 { "user": { ... } }`

## Reference data (public)
| Endpoint | Returns |
|---|---|
| `GET /countries` | all destination countries `{ id, code, nameEn, nameAr, region }` |
| `GET /countries/search?q=sau&limit=10` | prefix/keyword search over English and Arabic names (`q=السع`, `q=arab`) |
| `GET /visa-types` | the 9 visa types |
| `GET /cities` | cities with coordinates |
| `GET /centers` | application centers |

## Visas
### `GET /visas`
Query (all optional): `country` (code like `SA` or id), `type` (code like `TOURIST` or id), `q` (country name search),
`maxFee`, `maxProcessingDays`, `sortBy` = `fee | processingDays | country | type` (default `country`),
`order` = `asc | desc`, `algorithm` = `merge | quick` (which of our own sort implementations to use).
```json
{ "count": 2, "sortBy": "fee", "order": "asc", "algorithm": "merge",
  "visas": [ { "id": 41, "country": { "id": 3, "code": "TR", "nameEn": "Turkey", "nameAr": "تركيا" },
               "visaType": { "id": 1, "code": "TOURIST", "nameEn": "Tourist", "nameAr": "سياحة" },
               "fee": 42, "currency": "USD", "processingDays": 7, "validityDays": 90, "maxStayDays": 30 } ] }
```
Sorting is done in C++ by `mergeSort` / `quickSort` from `src/algorithms/sorting.hpp`, with the visa id as tie-breaker.

### `GET /visas/{id}`
The visa object plus `"requiredDocuments": [ { "id", "nameEn", "nameAr", "mandatory" } ]`. `404 VISA_NOT_FOUND`.

## Appointments
### `GET /appointments/nearest?visaTypeId=1&cityId=1&limit=3`
Finds the nearest application centers (by travel time from the user's city, using Dijkstra over the centers graph)
that still have a free future slot for the visa type.
```json
{ "visaTypeId": 1, "fromCity": { "id": 1, "nameEn": "Cairo", ... },
  "results": [ { "rank": 1, "center": { "id": 6, "code": "ALX-DT", ... }, "routeMinutes": 170,
                 "path": [ { "id": 1, "code": "CAI-DT", ... }, { "id": 6, "code": "ALX-DT", ... } ],
                 "earliestSlot": { "id": 912, "centerId": 6, "date": "2026-11-01", "time": "09:00", "capacity": 6, "booked": 0, "remaining": 6 },
                 "nextSlots": [ ... up to 3 ... ] } ],
  "serverTime": { "date": "2026-10-31", "time": "14:05:11" } }
```
With the demo seed, a Cairo user asking for Tourist visas gets a farther center first because the next 7 days are full at the Cairo/Giza centers.
Errors: `404 VISA_TYPE_NOT_FOUND`, `404 CITY_NOT_FOUND`, `404 NO_CENTER_IN_CITY`.

### `GET /appointments/slots?centerId=6&visaTypeId=1&limit=30`
Upcoming free slots of one center (for the booking wizard).

### `POST /admin/graph/reload` (Admin)
Reloads centers and graph edges after an admin changed them. `200 { "reloaded": true }`.

## Bookings (auth)
Booking statuses: `Submitted, PaymentPending, Paid, DocumentsUnderReview, AdditionalDocumentsRequired,
AppointmentConfirmed, Approved, Rejected, Cancelled`. A new booking starts as `PaymentPending`.

### `POST /bookings`
```json
{ "visaId": 41, "slotId": 912, "travelDate": "2026-12-20",
  "applicant": { "fullName": "Ahmed Hassan", "passportNumber": "A12345678", "nationality": "Egyptian",
                 "dateOfBirth": "1990-05-17", "gender": "M", "passportExpiry": "2032-01-01",
                 "phone": "+20 100 000 0011", "email": "ahmed@example.com" } }
```
Required: `visaId`, `slotId`, and the applicant's `fullName`, `passportNumber` (6-12 capital letters/digits), `nationality`,
`dateOfBirth`, `passportExpiry` (valid at least 6 months after the travel/appointment date). `travelDate` is optional
(within one year after the appointment).
`201` -> the booking (see below). The slot is locked and its counter updated in one database transaction, so the last
place can be given to only one person: the other request gets `409 SLOT_FULL`.

Booking object:
```json
{ "id": 51, "reference": "VB-7K3M9XQ2", "status": "PaymentPending", "fee": 42, "currency": "USD",
  "travelDate": "2026-12-20", "createdAt": "2026-10-31T12:05:11Z", "updatedAt": "2026-10-31T12:05:11Z",
  "visa": { "id": 41, "country": { "code": "TR", ... }, "visaType": { "code": "TOURIST", ... } },
  "appointment": { "slotId": 912, "date": "2026-11-01", "time": "09:00",
                   "center": { "id": 6, "code": "ALX-DT", "nameEn": "...", "nameAr": "...", "city": { "id": 3, ... } } },
  "applicant": { "fullName": "...", "passportNumber": "...", ... },
  "timeline": [ { "status": "Submitted", "from": null, "note": "Booking created", "at": "..." },
                { "status": "PaymentPending", "from": "Submitted", "note": "Waiting for payment", "at": "..." } ] }
```
(`applicant` and `timeline` are included in single-booking responses; the list has neither.)

### `GET /bookings`
The caller's bookings, newest first.

### `GET /bookings/{id}`
Owner, Admin or Agent only; anyone else gets `404`.

### `POST /bookings/{id}/cancel`
Allowed while the status is `Submitted ... AppointmentConfirmed`. Frees the slot. `409 INVALID_STATUS` otherwise.

### `POST /bookings/{id}/reschedule`
`{ "slotId": 930 }` - same visa type, in the future, with room. `409 SLOT_FULL`, `422 SLOT_VISA_MISMATCH`, `409 INVALID_STATUS`.

### `GET /bookings/track/{reference}` (public)
Status and timeline by reference code, without any personal data (no names, passport, fee or user id).
`404 BOOKING_NOT_FOUND` for unknown references.

## Status workflow
A booking moves only along these steps (anything else returns `409 INVALID_TRANSITION` with the allowed targets):

| From | Allowed next statuses |
|---|---|
| Submitted | PaymentPending, Cancelled |
| PaymentPending | Paid, Cancelled |
| Paid | DocumentsUnderReview, Cancelled |
| DocumentsUnderReview | AdditionalDocumentsRequired, AppointmentConfirmed, Rejected, Cancelled |
| AdditionalDocumentsRequired | DocumentsUnderReview, Rejected, Cancelled |
| AppointmentConfirmed | Approved, Rejected, Cancelled |
| Approved, Rejected, Cancelled | none (final) |

Every change is written to the booking's timeline, creates a notification and a simulated e-mail, and cancelling frees the appointment slot.

## Payments (auth, simulated)
Nothing real is charged. A pretend gateway answers, and only the **last 4 digits** of the card are stored; the card number, expiry and CVC are never saved or logged.

### `POST /payments/simulate`
```json
{ "bookingId": 51, "cardNumber": "4242424242424242", "cardHolder": "Ahmed Hassan", "expiry": "12/35", "cvc": "123" }
```
The booking must be yours and in status `PaymentPending`. `200` always carries a result (a declined card is a normal answer):
```json
{ "success": true,
  "payment": { "id": 9, "bookingId": 51, "amount": 42.0, "currency": "USD", "method": "SimulatedCard", "cardLast4": "4242",
               "status": "Success", "providerRef": "SIM-3FA91C07B2", "failureReason": null, "createdAt": "2026-11-03T10:15:00Z" },
  "booking": { "...": "the booking, now with status Paid and the new timeline entry" } }
```
On a decline `success` is `false`, `payment.status` is `Failed`, `payment.failureReason` is one of `CARD_DECLINED`, `INSUFFICIENT_FUNDS`, `CARD_EXPIRED`, `INCORRECT_CVC`, and the booking stays `PaymentPending` so the applicant can try again.
Errors: `400 VALIDATION_ERROR` (fields `cardNumber` failing the Luhn check, `cardHolder`, `expiry`, `cvc`), `404` (not your booking), `409 ALREADY_PAID` / `INVALID_STATUS`. Two simultaneous payments for one booking: exactly one succeeds, the other gets `409 ALREADY_PAID`.

**Test cards:** any Luhn-valid number is approved, except `4000 0000 0000 0002` (declined), `4000 0000 0000 9995` (insufficient funds), `4000 0000 0000 0069` (expired), `4000 0000 0000 0127` (wrong CVC). A card whose expiry month is over is declined as expired. `4242 4242 4242 4242` always works.

### `GET /payments/{bookingId}`
`{ "booking": { ... }, "payments": [ ... newest first ... ] }` for the owner, an admin or an agent (used by the receipt page).

## Notifications (auth)
Created automatically for: a new booking (`booking.created`), a new appointment (`booking.rescheduled`), every status change (`status.<Status>`), a payment result (`payment.success`, `payment.failed`) and an appointment reminder (`reminder.appointment`, 24 hours before). Each one also writes a simulated e-mail (in the user's preferred language) to `EmailOutbox`.

### `GET /notifications?limit=50&unread=true`
```json
{ "unread": 2,
  "items": [ { "id": 31, "category": "Payment", "event": "payment.success", "isRead": false, "bookingId": 51,
               "params": { "reference": "VB-7K3M9XQ2", "amount": "42.00", "currency": "USD", "last4": "4242", "providerRef": "SIM-3FA91C07B2" },
               "legacyText": null, "createdAt": "2026-11-03T10:15:00Z" } ] }
```
The text is built by the front-end from `event` + `params` (so it follows the user's language). Rows created before this format have `legacyText` instead.

### `GET /notifications/unread-count` -> `{ "unread": 3 }`
### `POST /notifications/{id}/read` -> `{ "id": 31, "isRead": true, "unread": 2 }` (`404` if it is not yours)
### `POST /notifications/read-all` -> `{ "marked": 3, "unread": 0 }`

## Admin (Admin role)
### `POST /admin/bookings/{id}/status`
`{ "status": "DocumentsUnderReview", "note": "Documents received" }` - the note is shown to the applicant. `409 INVALID_TRANSITION` when the workflow does not allow it. Returns the updated booking.

### `POST /admin/reminders/run?hours=24`
Runs the reminder job now. The server also runs it every 15 minutes (`"reminders": { "intervalMinutes": 15, "windowHours": 24 }` in `app.config.json`). `hours` widens the window, which is handy for a demo: `{ "created": 2, "windowHours": 72 }`.

## Admin panel API (Admin role only)
Every write below runs in one transaction **together with its audit-log row** (`GET /admin/audit`), so a change is either fully saved and logged or not saved at all. Updates (`PUT`) are partial: send only the fields you want to change. Common errors: `400 VALIDATION_ERROR` (with `fields`), `404 *_NOT_FOUND`, `409 DUPLICATE` (a unique value already exists), `409 IN_USE` (it is referenced by other data: deactivate instead of deleting).

| Method and path | What it does |
|---|---|
| `GET /admin/stats` | Dashboard: `totals` (users, bookings, active bookings, revenue, payments, centers, countries, free slots), `bookingsByStatus`, `bookingsPerCenter`, `revenueByDay` (last 30 days), `topCountries`, `topVisaTypes`, `userGrowth` (new users per week). Revenue adds up successful simulated payments (all demo fees are in USD). |
| `GET /admin/bookings?q=&status=&sortBy=&order=&algorithm=&limit=&offset=` | Applications table. `q` searches reference, applicant name, e-mail and passport (prefix and word search, Arabic-aware, built on our PrefixIndex). `sortBy`: `createdAt`, `appointmentDate`, `status`, `fee`, `reference`, `applicant`, `country`. `algorithm`: `merge` or `quick` (our own sorts). Returns `{ total, items }`. |
| `GET /admin/bookings/{id}` | The booking (as the applicant sees it) plus `documents`, `payments` and `allowedNextStatuses`. |
| `POST /admin/bookings/{id}/status` | `{ "status": "...", "note": "..." }` - follows the status workflow (see above); notifies the applicant. |
| `POST /admin/uploaded-documents/{id}/review` | `{ "status": "Accepted" \| "Rejected" \| "Pending" }` |
| `GET /admin/export/bookings.csv` (same filters), `GET /admin/export/payments.csv` | CSV download (UTF-8 with BOM so Excel shows Arabic correctly; cells starting with `= + - @` get a leading apostrophe to block spreadsheet formula injection). |
| `GET/POST /admin/countries`, `PUT/DELETE /admin/countries/{id}` | `{ code, nameEn, nameAr, region, isActive }`. A deactivated country disappears from the public catalog. |
| `GET/POST /admin/visas?countryId=&visaTypeId=`, `PUT/DELETE /admin/visas/{id}` | `{ countryId, visaTypeId, fee, currency, processingDays, validityDays, maxStayDays, isActive }`. A fee change is visible to applicants at once. |
| `GET/POST /admin/visas/{id}/documents`, `PUT/DELETE /admin/documents/{id}` | Required documents: `{ nameEn, nameAr, mandatory }`. |
| `GET/POST /admin/centers`, `PUT/DELETE /admin/centers/{id}` | `{ code, cityId, nameEn, nameAr, address, latitude, longitude, phone, isActive, visaTypeIds }`. Each center lists the visa types it serves. |
| `PUT /admin/centers/{id}/services` | `{ "visaTypeIds": [1, 2] }` replaces the visa types the center serves. |
| `GET/POST /admin/connections`, `PUT/DELETE /admin/connections/{id}` | The graph used for "nearest appointment": `{ fromCenterId, toCenterId, minutes }` (stored once, smaller id first). Every response also has `unreachable`: active centers that can no longer be reached (an early warning when an edge is deleted). The in-memory graph is rebuilt after each change. |
| `GET /admin/slots?centerId=&visaTypeId=&from=&to=&limit=` | Slots with `capacity` and `booked`. |
| `POST /admin/slots/bulk` | `{ centerId, visaTypeId, from, to, times: ["09:00","11:00"], capacity, skipWeekdays: [5,6] }` (0 = Sunday; default skips Friday and Saturday; at most 120 days and 2000 slots). Slots that already exist are skipped: `{ requested, created, skipped }`. `422 CENTER_DOES_NOT_SERVE_TYPE` if the center does not offer that visa type. |
| `PUT /admin/slots/{id}` | `{ "capacity": 5 }` - `409 BELOW_BOOKED` if people are already booked beyond it. |
| `DELETE /admin/slots/{id}` | `409 HAS_BOOKINGS` when someone booked it. |
| `GET /admin/users`, `POST /admin/users` | Create a **Support Agent**: `{ fullName, email, password, phone?, language? }` (`409 EMAIL_TAKEN`). The password is hashed and never logged. |
| `PUT /admin/users/{id}` | `{ "isActive": false }` - you cannot deactivate yourself (`CANNOT_DEACTIVATE_SELF`) and admin accounts are protected (`ADMIN_PROTECTED`). |
| `GET /admin/audit?limit=100` | Newest first: who, what (`visa.update`, `connection.create`, ...), which record, the changed fields (`{ "fee": { "from": 60, "to": 75 } }`) and the IP address. |
| `GET /admin/benchmarks?quick=true` | Times every algorithm on growing inputs (JSON, ready to chart). `quick=false` uses the full sizes (up to 100,000 elements): use a Release build for meaningful numbers. Only one run at a time (`409 BUSY`). |
| `POST /admin/reminders/run?hours=24` | See Notifications. |

## AI assistant (see AI.md)
### `GET /chat/status`
`{ "enabled": true, "providers": ["groq", "ollama"], "fallback": "faq" }`: which services are ready (no secrets).

### `POST /chat`
Open to visitors; a valid token raises the rate limit. Body: `{ "language": "ar" | "en", "messages": [ { "role": "user" | "assistant", "content": "..." } ] }` (1 to 30 messages, the last one from the user, each up to 4000 characters).
`200`: `{ "reply": "...", "source": "groq" | "ollama" | "tracking" | "faq", "model": "...", "redacted": 2, "language": "en" }`. `redacted` is how many personal details were removed from the last question before it was processed. Errors: `400 VALIDATION_ERROR`, `429 RATE_LIMITED` (with `Retry-After`).

## Human support (see SUPPORT.md)
| Method and path | Who | What it does |
|---|---|---|
| `GET /support/status` | anyone | `{ agentsOnline, waiting }` |
| `POST /support/conversations` | signed in | Escalate: `{ transcript: [{role, content}], message?, language, bookingId? }`. `201` for a new conversation, `200` when the applicant already has an open one. Returns `{ created, conversation, messages }` |
| `GET /support/conversations/current` | signed in | The applicant's open conversation: `{ conversation \| null, messages }` |
| `GET /support/conversations/{id}/messages?after=N` | owner, agent, admin | Messages after id `N` (polling) and the conversation state |
| `POST /support/conversations/{id}/messages` | owner, assigned agent | `{ content }` (max 1000 characters). `409 CONVERSATION_CLOSED`, `403 FORBIDDEN`, `429 RATE_LIMITED` |
| `POST /support/conversations/{id}/close` | owner, assigned agent, admin | `{ rating?: 1-5, comment? }` (rating and comment only count when the applicant closes) |
| `POST /support/conversations/{id}/claim` | agent, admin | Take a waiting conversation. `409 ALREADY_CLAIMED` if somebody else did |
| `PUT /support/conversations/{id}/notes` | agent, admin | `{ notes }` internal notes (max 1000 characters) |
| `GET /support/inbox?scope=waiting\|mine\|closed` | agent, admin | The list, newest activity first (waiting: oldest first) |
| `GET / PUT /support/availability` | agent, admin | `{ online }` |

A conversation: `{ id, status: Escalated \| HumanActive \| Closed, subject, agentName, bookingReference, rating, queuePosition (while waiting), createdAt }`; for staff also `userName`, `agentId`, `notes`. A message: `{ id, sender: user \| agent \| bot \| system, text, agentName?, event?, arg?, createdAt }` (system lines carry an `event` such as `joined` or `closed`, translated by the front-end).

`POST /chat` now also returns `suggestHuman` (the front-end shows the **Talk to a human** button) and `source: "handoff"` when the question asked for a person.

## Security notes
- Passwords: PBKDF2-HMAC-SHA256, 120000 iterations, random salt. Tokens: HS256, secret from `JWT_SECRET`.
- All SQL uses bound parameters; Arabic text is sent to SQL Server as hex-encoded UTF-16 (see `db/sql_text.hpp`).
- Unknown and unauthorized bookings both return 404, so ids cannot be probed.
