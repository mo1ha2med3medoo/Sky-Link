# Visa Booking System

C++17 REST API (Crow + nanodbc + SQL Server) with a React (Vite) front-end.
Read `PROJECT_CONTEXT.md` (Prompt 0) before each task.

## Prerequisites (already installed on the dev machine)
VS Code, Git, CMake, Ninja, MSVC Build Tools, vcpkg at `C:\vcpkg`
(crow, nlohmann-json, curl[ssl], nanodbc, openssl, gtest), Node.js LTS,
SQL Server Express `localhost\SQLEXPRESS01`, ODBC Driver 18.

## Run the back-end
Open **Developer PowerShell for VS 2022** (so `cl.exe` is on PATH), then:

```powershell
cd backend
cmake --preset default
cmake --build --preset default
cd build
.\visa_api.exe
```

In another PowerShell window:

```powershell
Invoke-RestMethod http://localhost:8080/health
```

Expected: `status = ok`, `database.connected = True`.
(`/health` connects to `master` for now; Task 2 creates `VisaBooking` and
the connection string in `backend/config/app.config.json` switches to it.)

Config can be overridden with environment variables:
`PORT`, `DB_CONNECTION_STRING`, `CONFIG_PATH`. Secrets (`GROQ_API_KEY`, `GEMINI_API_KEY`,
`JWT_SECRET`) only come from the environment. See `.env.example`.

## Run the front-end
```powershell
cd frontend
npm install
npm run dev
```
Open http://localhost:5173. The home page shows the `/health` result and has
Arabic/English (RTL/LTR) and dark/light toggles.

## Troubleshooting
- `cl` / compiler not found: use Developer PowerShell for VS 2022, or in VS Code
  pick the kit "Visual Studio Build Tools 2022 Release - amd64".
- `Could not find Crow/nanodbc`: run `C:\vcpkg\vcpkg list` and confirm the libraries exist for `x64-windows`.
- Home page says "cannot reach the server": the back-end is not running, or the
  port differs; set `VITE_API_URL` in `frontend/.env`.
- `database.connected = False`: read the message shown; check that the
  `MSSQL$SQLEXPRESS01` service is running.
