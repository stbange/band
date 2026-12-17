# Hard RPG Rules, Point-Buy & Infinite Roster Specification

## Purpose
Defines the unmanipulable C11 RPG rulebook (`band_rules`), 7-stat point-buy character creation, infinite-roster Band management with up to 6 active combat slots, turn-based combat actions, natural resource limits, and companion tactical suggestion compliance.

## Requirements

### Requirement: Hard C11 RPG Rulebook Firewall
The C11 core SHALL own and enforce all authoritative RPG state, stat formulas, point-buy budgets, turn order, inventory weights/slots, resource deductions, and combat outcomes so neither AI models nor external Lua scripts can cheat or mutate illegal state.

#### Scenario: Rejection of illegal Lua or AI state mutation
- **WHEN** an AI action or Lua bridge command attempts to deal arbitrary damage, spend unowned potions, cast an unknown spell, or exceed stat/point-buy caps
- **THEN** `band_rules` rejects the command with a validation error and leaves authoritative party state unchanged

### Requirement: Seven-Stat Point-Buy Character Creation
Characters SHALL be created with a fixed, deterministic point-buy budget distributed across the 7 core attributes (`Might`, `Intellect`, `Personality`, `Endurance`, `Accuracy`, `Speed`, `Luck`), an archetype, and optional description/traits.

#### Scenario: Exact budget enforcement at creation
- **WHEN** a player creates a character whose stat allocation exceeds the configured point-buy budget or drops below minimum attribute bounds
- **THEN** character creation fails validation and reports the exact point discrepancy

### Requirement: Infinite Roster with Six Active Combat Slots
The Band roster SHALL grow dynamically with no fixed headcount cap, while combat deployment SHALL be limited to at most 6 active slots (`slot 0` for the player-controlled main character and `slots 1..5` for autonomous AI companions). Outside combat, the player SHALL be able to inspect, converse with, equip/trade with, and swap formation among all Band members.

#### Scenario: Recruiting beyond six and swapping combat formation
- **WHEN** the Band recruits an 8th companion at a tavern or camp
- **THEN** all 8 members remain accessible out of combat and any 5 AI members can be swapped into active combat slots `1..5` while slot `0` remains the player main character

### Requirement: Turn-Based Combat Actions and Classic Conditions
Active combatants SHALL act in `Speed`-based turn order with explicit legal-action enumeration (`attack_melee`, `attack_ranged`, `cast_spell`, `swap_weapon`, `use_potion`, `guard`, `reposition_row`, `flee`) and classic status conditions (`poisoned`, `asleep`, `weak`, `cursed`, `insane`, `unconscious`, `dead`).

#### Scenario: Companion turn legal action enforcement
- **WHEN** an AI companion takes a turn in combat with 2 weapons, 1 healing potion, and insufficient SP for a high-tier spell
- **THEN** the enumerated legal actions permit melee/weapon swap/potion/guard/flee and omit the unaffordable spell

### Requirement: Natural Resource Limits on Roster Size
Travel days and camp rests SHALL consume daily rations and accrue companion daily wages/loot shares across the entire Band; food, gold, healing supply, or gear shortfalls SHALL lower morale and trust, apply `weak`/`hungry` penalties, and trigger desertion if unaddressed.

#### Scenario: Unpaid and unfed Band morale decay
- **WHEN** the Band rests or travels with fewer rations or coins than required by the full roster headcount
- **THEN** under-supplied companions suffer morale/trust decay, voice complaints in the Language Brain, and may depart after consecutive unmitigated shortfalls

### Requirement: Player Tactical and Gear Suggestions
The player SHALL be able to suggest combat tactics or equipment changes to AI companions; each companion SHALL independently accept, debate, or refuse suggestions based on personality traits, morale, trust, and survival risk.

#### Scenario: Low-morale refusal of risky tactical order
- **WHEN** a player suggests an aggressive charge to a low-morale, cautious companion at critical HP
- **THEN** the companion declines or pushes back in character while still choosing a legal action under `band_rules`
