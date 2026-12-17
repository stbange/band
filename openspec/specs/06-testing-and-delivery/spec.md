# OpenSpec, >=95% Coverage, Automated Game Testing & GitHub Pages Delivery Specification

## Purpose
Defines quality gates, unit and automated playtest requirements, dual-licensing compliance, `main`-branch CI/CD, and GitHub Pages deployment for Band.

## Requirements

### Requirement: Strict OpenSpec Living Specifications
All specifications under `openspec/specs/` SHALL remain synchronized with implemented features and pass `openspec validate --specs --strict` with zero errors.

#### Scenario: Spec validation runs in CI on main
- **WHEN** CI runs on a commit to `main`
- **THEN** `openspec validate --specs --strict` succeeds with exit code `0`

### Requirement: At Least 95 Percent Unit Test Line Coverage
First-party C sources (`src/*.c`) and first-party game Lua scripts (`game/scripts/*.lua`) SHALL achieve at least `95.0%` combined and per-group line coverage measured by `tests/check_coverage.py`.

#### Scenario: Coverage gate checks both C and Lua
- **WHEN** `ctest` and the headless Lua unit/playtest suite finish in a coverage build
- **THEN** `tests/check_coverage.py` verifies `>= 95.0%` line coverage across `src/*.c` and `game/scripts/*.lua`

### Requirement: Automated Engine Conformity, Spatial Doctor, and Playtest Gates
Every milestone SHALL pass strict engine conformity checks (`check_conformity.py --strict game`), multi-seed headless spatial doctor audits (`--headless --doctor --fuzz-seeds`), deterministic headless playtests (`--test tests/playtest.lua`), and Web bundle verification (`tests/check_web_bundle.py`).

#### Scenario: Headless automated game test verifies full loop
- **WHEN** `band` executes `game/tests/playtest.lua` with `--seed 42`
- **THEN** worldgen, tile-step movement, camp roster swap, combat actions, emotion transitions, and card export assertions pass deterministically

### Requirement: Dual Licensing, Main-Only Workflow, and GitHub Pages Deployment
All development SHALL reside on the `main` branch of `stbange/band`; code SHALL be licensed under MIT, original art/audio under CC BY 4.0, CI SHALL deploy the Emscripten Web/WebXR build to GitHub Pages, and `README.md` SHALL link directly to the GitHub Pages URL at the top.

#### Scenario: Pushing main updates the live GitHub Pages showcase
- **WHEN** a verified commit lands on `main`
- **THEN** GitHub Actions runs OpenSpec, coverage, cross-platform builds, and deploys `dist/` to `https://stbange.github.io/band/`
