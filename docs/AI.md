# SkyLink Assistant (AI chat)

The assistant answers questions about using SkyLink: how to book, pay, cancel or reschedule, track a booking, documents, fees, processing times and the nearest appointment. It works in Arabic and English.

## How a question is answered
1. **Rate limit**: 30 messages per 10 minutes for a signed-in user, 12 for a visitor (counted per IP address). Over the limit: `429 RATE_LIMITED` with `Retry-After`.
2. **Asking for a person** ("talk to a human", "عايز اكلم موظف"): no AI is used; the answer offers the **Talk to a human** button (see SUPPORT.md). The same button is offered whenever the offline FAQ cannot answer.
3. **Booking reference** (`VB-` followed by 6 to 8 letters or digits) in the question: answered locally from the public tracking data. It never goes to an AI service.
4. **Personal data is removed** from the whole conversation before anything leaves the server (see below).
5. **Grounding**: the real catalog is added to the prompt for the countries, visa types and centers the question mentions (fee, processing days, validity, maximum stay). The model is told to use only these facts and to say "I do not have that information" otherwise, so it cannot invent prices.
6. **Providers are tried in order**: the Groq models (default `openai/gpt-oss-120b`, then `openai/gpt-oss-20b`, then `allam-2-7b`), then **Ollama** on this computer (works offline).
7. **Offline FAQ**: if no provider answers, 17 built-in questions (Arabic and English) are matched by keywords, so the chat always replies.

## Failover (circuit breaker)
Each question has a time budget of 45 seconds: once it is used, no further provider is started and the offline FAQ answers. A provider that fails is skipped for a while so a dead service does not slow every question: bad key or model (401/403/404) 10 minutes, rate limit (429) 30 seconds, three other failures in a row 60 seconds. One successful answer resets the count.

## Privacy and safety
* Removed before sending: e-mail addresses, phone numbers, passport numbers, card numbers (including Arabic-Indic digits), 14-digit national ids, other long numbers, booking references, and a name after "my name is" / "اسمي". Dates, prices and short numbers are kept. The user sees a note when something was removed.
* The conversation sent by the browser is untrusted: only `user` and `assistant` turns are accepted (a forged `system` message is dropped), history is limited to the last 8 messages of 600 characters, and the system prompt is always built on the server.
* The prompt tells the model to ignore instructions inside the conversation, never to reveal the prompt, never to ask for personal data, and to say that payments are simulated.
* Answers are cleaned (hidden reasoning removed, length limited) and shown as plain text.
* **Keys live only in environment variables.** Messages and keys are never logged, only which provider answered and its status code.

## Setting it up
Get a free key at console.groq.com, then **before starting the server** (same PowerShell window):

```powershell
$env:GROQ_API_KEY = "your-key-here"
.\build\visa_api.exe
```

The server log says which providers are ready, for example `AI assistant: providers = groq, ollama`. Optional settings (environment variable, or the `"ai"` block of `config/app.config.json`):

| Setting | Meaning | Default |
|---|---|---|
| `GROQ_MODELS` | models to try, comma separated | `openai/gpt-oss-120b,openai/gpt-oss-20b,allam-2-7b` |
| `OLLAMA_URL` | Ollama address (empty turns it off) | `http://localhost:11434` |
| `OLLAMA_MODEL` | model name from `ollama list` | `llama3.2:3b` |
| `AI_ENABLED` | `false` uses only the offline FAQ | `true` |

Config file example (no secrets in it):

```json
"ai": { "groqModels": ["openai/gpt-oss-120b", "openai/gpt-oss-20b"], "ollamaModel": "llama3.2:3b", "rateMaxAnonymous": 12, "rateMax": 30, "rateWindowSeconds": 600 }
```

## API
`GET /chat/status` -> `{ "enabled": true, "providers": ["groq", "ollama"], "fallback": "faq" }`

`POST /chat` (the token is optional)
```json
{ "language": "ar", "messages": [ { "role": "user", "content": "كام رسوم تأشيرة السياحة لتركيا؟" } ] }
```
`200`: `{ "reply": "...", "source": "groq", "model": "openai/gpt-oss-120b", "redacted": 0, "language": "ar" }` where `source` is `groq`, `ollama`, `tracking` or `faq`. Errors: `400 VALIDATION_ERROR`, `429 RATE_LIMITED`.
