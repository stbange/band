# Procedural World, Storyline, Endless Sandbox & Extensible Lua Split Specification

## Purpose
Defines seeded generation of worlds, history, storyline, endless sandbox content, classic Might & Magic IV/V tile-step exploration, and the clean C11/Lua extensibility boundary.

## Requirements

### Requirement: Seeded World, History, Monsters, Loot, and Gear
From a single world seed, the game SHALL procedurally generate terrain/climate, civilization history, polities, towns, ruins, dungeons, enemy species, weapons, armor, potions, and spells using `eng.gen.*`, `eng.procgen.*`, and external JSON templates in `game/data/`.

#### Scenario: Deterministic world generation across platforms
- **WHEN** two runs boot with the same world seed `42`
- **THEN** `worldgen.lua` produces identical town names, polity histories, dungeon layouts, and starting encounters

### Requirement: Procedural Main Storyline and Endless Sandbox Mode
Each generated world SHALL weave a multi-act main storyline tied to its synthesized history and key relics, while also supporting an endless sandbox with infinitely streaming frontier regions, scaling dungeons, dynamic contracts, and dimensional rifts carrying the existing Band to fresh world seeds.

#### Scenario: Endless sandbox continues after main storyline completion
- **WHEN** the Band completes the main storyline confrontation or enters a dimensional frontier rift
- **THEN** new procedural regions, scaling contracts, and fresh world seeds remain playable with the existing Band roster and inventory

### Requirement: Classic Might & Magic IV/V Tile-Step Exploration
Exploration in overworld, towns, and dungeons SHALL default to smooth-tweened discrete grid tile movement and 90-degree turning (while respecting wall/door collision and Stereo WebXR head-look).

#### Scenario: Smooth tile step stops cleanly at dungeon walls
- **WHEN** the player presses forward toward a solid voxel dungeon wall or locked gate
- **THEN** the party remains on its valid grid tile, plays a bump cue, and prevents passing through solid geometry

### Requirement: Unbaked External Lua and Asset Extensibility
All gameplay scripts (`game/scripts/*.lua`), JSON catalogs (`game/data/*.json`), localization files (`game/locales/*.json`), and art/audio assets (`game/assets/`) SHALL remain unbaked beside the binary and emit `eng.mod.*` hooks so users and modders can extend or customize content without recompiling C code.

#### Scenario: Mod overlay extends catalog without touching C binary
- **WHEN** an external mod or edited Lua script adds new banter hooks, quests, or item flavor in `game/`
- **THEN** the binary loads the updated scripts and assets at boot while `band_rules` continues enforcing core RPG balance
