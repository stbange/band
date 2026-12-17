## Engine (`stbange/engine`)
- Engine checkout lives in `engine/` (do not edit `engine/src/` unless asked for an engine feature).
- Before editing game code, read `engine/.agents/skills/engine-gamedev/SKILL.md`, `engine/lua/eng_api.lua`, and `engine/assets/shared/catalog.json` (plus `engine/.agents/skills/engine-server/SKILL.md` for online servers).
- Use right-handed coordinates (`+X` right, `+Y` up, `-Z` forward, `1.0 = 1m`), strict Lua 5.1 + `bit.*`, and seeded `eng.math.*` RNG.
- Verify every milestone with:
  1. `python3 engine/.agents/skills/engine-conformity-check/scripts/check_conformity.py --strict game`
  2. `./engine/build/engine --repo-root engine --headless --doctor --fuzz-seeds 3 --game game`
  3. `./engine/build/engine --repo-root engine --headless --game game --test tests/playtest.lua --seed 42 --max-frames 300`
- To upgrade `engine/` later, pull `main` in `engine/` and follow `engine/.agents/skills/engine-upgrade/SKILL.md`.

## Band Project Architecture
- `engine/` remains unmodified (`engine::core`); Band's thin pure-C11 host lives in `src/`, and all external unbaked Lua 5.1 scripts, JSON data, locales, and assets live beside the binary in `game/`.
- Code is licensed under the MIT License (`LICENSE`). Original Band art, portraits, textures, models, and audio under `game/assets/` are licensed under CC BY 4.0 (`ASSETS_LICENSE.md` and `game/assets/LICENSE`).
- Hard RPG rules, point-buy validation, roster capacity/upkeep, and combat action legality live in C (`src/band_rules.c`); Lua scripts (`game/scripts/*.lua`) propose actions through a sandboxed bridge and cannot bypass stats, turn order, inventory, or rule invariants.
- Follow Ponytail discipline (smallest complete implementation), OpenSpec strict validation (`OPENSPEC_TELEMETRY=0 openspec validate --specs --strict`), `>= 95.0%` line coverage on both `src/*.c` and `game/scripts/*.lua`, and a `main`-branch-only workflow deployed to GitHub Pages.
