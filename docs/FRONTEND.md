# Front-end (React)

React 18 + Vite + React Router + Axios + Tailwind. Arabic/English with RTL/LTR, light/dark mode, responsive.
The API address comes from `VITE_API_URL` (default `http://localhost:8081`).

## Run
```powershell
cd frontend
npm.cmd install          # first time, and after package.json changes
npm.cmd run dev          # http://localhost:5173  (the back-end must be running on 8081)
npm.cmd test             # unit tests for the helper libraries (no browser needed)
npm.cmd run build        # production build into dist/
```
Demo accounts are listed in `database/README.md` (the login page also has a "Fill the demo account" button).

## Pages
| Route | Page | Needs login |
|---|---|---|
| `/` | Landing: hero + quick search, stats, how it works, visa types, countries, testimonials (demo), business model, FAQ | no |
| `/visas` | Visa search: filters, sort (merge / quick sort), URL keeps the filters | no |
| `/visas/:id` | Visa details and required documents | no |
| `/appointments` | Nearest appointment finder with the centers map, route and slots | no |
| `/book/:visaId` | Booking wizard: appointment, applicant, documents, review, then confirmation with reference + QR + print | yes |
| `/bookings`, `/bookings/:id` | My bookings, details, cancel, reschedule | yes |
| `/track`, `/track/:reference` | Public tracking with a status timeline (the QR code opens this) | no |
| `/pay/:bookingId` | Simulated card payment (test cards listed on the page) | yes |
| `/receipt/:bookingId` | Printable payment receipt | yes |
| `/notifications` | Notification list (the bell in the navbar shows the unread count) | yes |
| `/profile` | Account details, language, sign out | yes |
| `/login`, `/register` | Authentication | no |

## Structure (`frontend/src`)
- `api/` - `client.js` (axios, token, error normalization, auto-logout on 401), `endpoints.js` (one function per API call)
- `store/` - `auth.jsx` (session, token stored in localStorage, logs out when the token expires), `refdata.jsx` (countries, types, cities, centers loaded once), `toast.jsx`
- `lib/` - plain helpers that are unit-tested: `validation.js`, `dates.js`, `format.js`, `geo.js` (map projection), `jwt.js`, `status.js`
- `components/` - layout, UI pieces, `CentersMap.jsx` (SVG map), `StatusTimeline.jsx`, `SlotPicker.jsx`, `RescheduleDialog.jsx`, `BookingQr.jsx`
- `pages/` - one file per route
- `i18n/` - `ar.json`, `en.json` (the same keys in both; plural forms for Arabic included)

## Notes and limits
- Payments and embassy integrations are simulated; every booking and payment page says so.
- The documents step is a checklist (documents are checked at the center). Online upload is not part of this prototype.
- Server error codes (`SLOT_FULL`, `INVALID_CREDENTIALS`, ...) are translated under `errors.*` in both languages.
