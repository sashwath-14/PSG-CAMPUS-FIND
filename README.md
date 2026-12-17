# PSG CAMPUS FIND — C backend prototype

A campus Lost & Found prototype with a C HTTP server and responsive HTML/CSS/JS frontend.

## Features
- Separate Student and Staff demo sign-in
- Report lost/found items with details and optional photo
- Shared report feed
- Description-based possible-match scoring
- Staff review / mark returned
- Browser notifications inside the app
- C backend serves the frontend and exposes JSON API routes
- JSONL file storage for local demonstration

## Demo accounts
- Student: `student@psg.edu` / `student123`
- Staff: `staff@psg.edu` / `staff123`

These are demonstration-only credentials. Do not use real PSG passwords or personal data.

## Run locally (Linux/macOS/WSL)
```bash
gcc -std=c11 -O2 -Wall -Wextra -D_POSIX_C_SOURCE=200809L server.c -o campus-find
./campus-find
```
Open http://localhost:8080

On Windows, use WSL (Ubuntu) or compile with a POSIX-compatible environment. The server uses POSIX sockets.

## API
- `GET /health`
- `GET /api/reports`
- `POST /api/reports` JSON body:
  `{ "type":"lost", "item":"Black wallet", "category":"Wallet", "color":"Black", "description":"...", "location":"Library", "date":"2026-12-17", "photo":"data:image/jpeg;base64,..." }`
- `POST /api/reports/return` JSON body: `{ "id": 123 }`

## Important prototype limitations
1. Login is a client-side demo gate, not secure authentication.
2. JSONL storage is suitable for local demonstration only. Free hosting filesystems may be ephemeral; connect Supabase/Postgres + object storage before real campus-wide use.
3. Photo data is stored with the report for demonstration. A production version should store images in object storage and keep only URLs in the database.
4. Match scores are heuristic text comparisons, not AI image recognition.
5. Staff review and owner verification are required before returning property.
6. Obtain college approval before presenting this as an official PSG service.
