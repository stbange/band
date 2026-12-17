# Dual-Brain AI & Multi-Provider Transport Specification

## Purpose
Defines the dual Decision/Language AI architecture, the data-driven multi-provider configuration (`providers.json`), the non-blocking async HTTPS transport (`band_http`) and wire adapters (`band_ai`), and browser BYOK/CORS/offline behavior.

## Requirements

### Requirement: Switchable Decision Model with Local C Tactical Engine
The tactical Decision Model SHALL support switching between a dedicated configurable Decision LLM (receiving C-enumerated legal actions and returning strict structured JSON) and a fast deterministic C11 utility scorer (`band_decision`), with automatic fallback to local scoring on network failure, timeout, parse error, or illegal action selection, and local scoring by default for bench gear updates across large rosters.

#### Scenario: Invalid Decision LLM output triggers deterministic fallback
- **WHEN** the Decision LLM returns malformed JSON or selects an illegal `action_id`
- **THEN** `band_decision` discards the response and executes a valid local tactical choice without stalling combat

### Requirement: Separate Language Model for Thoughts, Speech, and Memories
A independently configurable Language Model SHALL generate each companion's internal thoughts, spoken dialogue, 27-emotion state tag, suggestion reaction, and compact rolling episodic memory notes asynchronously, with deterministic offline personality-matched template fallback when no API key is configured or offline mode is active.

#### Scenario: Companion reacts in character without blocking frame loop
- **WHEN** a companion suffers heavy damage or the Band runs out of rations while a Language LLM request is in flight
- **THEN** the 60 FPS render/input loop continues uninterrupted and updates the companion's thought/speech log and portrait emotion when the async response completes

### Requirement: Data-Driven Multi-Provider Registry and Three Wire Adapters
Provider presets SHALL be declared externally in `game/data/providers.json` and served by three C11 wire adapters (`openai_compat`, `anthropic`, `gemini`), supporting Claude API, OpenAI API, Gemini API, OpenRouter, Venice API, OpenUncensored API, local Ollama/LM Studio servers, and any custom OpenAI-compatible base URL, with independent model selection for Decision, Language, and Portrait Image tasks.

#### Scenario: Adding a new OpenAI-compatible provider via data config
- **WHEN** a user or modder adds a new provider entry with `"adapter": "openai_compat"` and `"base_url"` in `game/data/providers.json`
- **THEN** the provider appears in the AI settings UI and executes chat completions without recompiling C code

### Requirement: Cross-Platform Non-Blocking HTTPS and Mockable Test Transport
The HTTPS layer (`band_http`) SHALL execute non-blocking requests via `libcurl` on Linux/macOS, WinHTTP on Windows, and `fetch()` on Emscripten Web, while exposing a clean transport mock hook so unit tests exercise every adapter without live network calls.

#### Scenario: Unit test exercises all three adapters offline
- **WHEN** unit tests register a mock HTTP handler on `band_http` and invoke OpenAI-compatible, Claude, and Gemini requests
- **THEN** request headers, JSON payloads, and response parsing are verified with zero external network traffic

### Requirement: Web BYOK Privacy, CORS Proxy Option, and Offline Demo Mode
On Emscripten Web builds, API keys SHALL be stored client-side in browser `localStorage` (with a session-only memory option), transmitted directly to the selected provider (including `anthropic-dangerous-direct-browser-access: true` for Claude) or through an optional user-configured CORS proxy URL, and never bundled into exported character cards or saves.

#### Scenario: Exporting a character card never leaks API credentials
- **WHEN** a player exports a `*.band.png` or `.bandchar.json` character card while providers are configured
- **THEN** the exported payload contains zero API keys, authorization headers, or proxy credentials
