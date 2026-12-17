# 27-Emotion Portraits & Portable Character Cards Specification

## Purpose
Defines the 27 Cowen & Keltner emotional portrait states, offline CC BY 4.0 starter portrait presets, the 3-tier custom portrait upload/generation flow, and self-contained portable `*.band.png` and `.bandchar.json` character cards.

## Requirements

### Requirement: Exact Twenty-Seven Berkeley Study Emotions
Portrait state selection SHALL support all 27 Cowen & Keltner emotions (`admiration`, `adoration`, `aesthetic_appreciation`, `amusement`, `anger`, `anxiety`, `awe`, `awkwardness`, `boredom`, `calmness`, `confusion`, `craving`, `disgust`, `empathic_pain`, `entrancement`, `excitement`, `fear`, `horror`, `interest`, `joy`, `nostalgia`, `relief`, `romance`, `sadness`, `satisfaction`, `sexual_desire`, `surprise`), defaulting to `calmness`, plus combat overlays.

#### Scenario: Mapping AI emotion output to portrait atlas cell
- **WHEN** a companion's Language Brain or combat event reports any of the 27 canonical emotions (or an alias/condition)
- **THEN** `band_emotions` resolves the deterministic emotion index (`0..26`) and active portrait atlas UV coordinates

### Requirement: Starter Portrait Presets with Full 27-Emotion Coverage
The game SHALL ship built-in CC BY 4.0 starter portraits under `game/assets/portraits/presets/`, each providing a complete 27-emotion atlas usable immediately with zero API calls or token spend.

#### Scenario: Offline character creation uses built-in 27-emotion presets
- **WHEN** a player creates a character in offline mode and selects a starter portrait preset
- **THEN** all 27 emotions and combat overlays render in the HUD without requiring any AI image API key

### Requirement: Three-Tier Custom Portrait Upload and Token-Cost Choice
When uploading a custom portrait image in Character Creation, the player SHALL be presented with an explicit choice—showing estimated API call/token cost before confirming—between: (a) keeping the static uploaded image (`0` tokens), (b) spending tokens via an image-capable AI provider to generate the 27 emotional variants, or (c) spending additional tokens to generate animated multi-frame versions of the 27 variants, with local caching and cancellation support.

#### Scenario: Static custom upload spends zero tokens
- **WHEN** a player uploads a custom PNG/JPG portrait and selects option (a) Static Image
- **THEN** zero image-generation API requests are dispatched and the static portrait displays with condition borders and state tints

#### Scenario: Generating emotional variants or animated sheets shows estimate first
- **WHEN** a player selects option (b) 27 Emotional Variants or option (c) Animated Variants
- **THEN** the UI displays the exact batch/call estimate and provider before dispatching async requests and caches generated atlases locally

### Requirement: Portable PNG Character Cards with Rules Re-Validation
Characters SHALL export and import seamlessly across Desktop and Web copies via self-contained PNG Character Cards (`*.band.png` storing CRC32-verified `band_char` JSON and optional `band_emo`/`band_anim` atlas PNG chunks) as well as `.bandchar.json`, and every import SHALL re-validate point-buy totals and equipment legality in `band_rules`.

#### Scenario: Tampered character card rejected on import
- **WHEN** a `*.band.png` card has corrupted CRC32 chunks or stats exceeding the hard point-buy budget
- **THEN** `band_char_io` rejects the illegal character data and logs a clear validation failure
