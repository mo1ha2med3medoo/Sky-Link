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

## Security notes
- Passwords: PBKDF2-HMAC-SHA256, 120000 iterations, random salt. Tokens: HS256, secret from `JWT_SECRET`.
- All SQL uses bound parameters; Arabic text is sent to SQL Server as hex-encoded UTF-16 (see `db/sql_text.hpp`).
- Unknown and unauthorized bookings both return 404, so ids cannot be probed.
