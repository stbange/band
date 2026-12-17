# Band

**Play online (Web & WebXR):** https://stbange.github.io/band/

**Band** is a turn-based retro-3D RPG inspired by *Might and Magic IV & V*, built in pure **C11 + SDL3 + OpenGL** on top of [`stbange/engine`](https://github.com/stbange/engine) with unbaked **Lua 5.1** scripts and assets sitting beside the binary.

## Highlights

- **Autonomous Party, Infinite Roster**: Directly control your main character while AI companions fight, equip gear, react, and speak autonomously. Recruit an unlimited Band roster; up to **6 fighters** deploy in battle, and natural resource constraints (rations, daily wages, loot shares, gear scarcity, and morale) naturally govern how large a company you can sustain.
- **Dual-Brain AI & Multi-Provider Support**: Separate configurable **Decision Model** (strict C-validated tactical JSON or instant local utility AI) and **Language Model** (thoughts, speech, episodic memory, and emotion selection) supporting **Claude**, **OpenAI**, **Gemini**, **OpenRouter**, **Venice**, **OpenUncensored**, local models, and custom OpenAI-compatible endpoints—plus a full offline mode.
- **27-Emotion Portraits & Portable Character Cards**: Built-in CC BY 4.0 starter portraits with all 27 Cowen & Keltner (UC Berkeley 2017) emotions, custom image upload with explicit token-cost choices *(static / 27 emotion variants / animated variants)*, and portable `*.band.png` character cards validated by hard C11 point-buy rules.
- **Low-Resolution Realism & Cross-Platform Reach**: Retro low-res HDR lens (`lowres_realism`), dynamic shadows, volumetric fog, Gerstner water, systemic fire/smoke/electricity, 3D meshes, voxels, and sprites—targeting **Windows**, **Linux**, **macOS**, **Emscripten Web** (with mobile touch controls), and **Stereo WebXR**.
- **Hard Rules, Extendable World**: Core RPG rules are enforced in C11 and cannot be manipulated by AI or scripts; worldgen, history, story arcs, endless sandbox content, catalogs, and AI prompts live in external `game/` Lua and JSON files.

## Quickstart

```bash
# Clone with engine submodule
git clone --recursive https://github.com/stbange/band.git
cd band

# Build native engine runner & Band host
cmake -S engine -B engine/build -DCMAKE_BUILD_TYPE=Release
cmake --build engine/build -j
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j

# Run headless checks & playtests
python3 engine/.agents/skills/engine-conformity-check/scripts/check_conformity.py --strict game
./build/band --repo-root engine --headless --doctor --fuzz-seeds 3 --game game
./build/band --repo-root engine --headless --game game --test tests/playtest.lua --seed 42 --max-frames 300

# Validate OpenSpec living specifications
OPENSPEC_TELEMETRY=0 openspec validate --specs --strict
```

## Licensing

- **Code** (`src/`, `game/scripts/`, `tests/`, `tools/`, `web/`): [MIT License](LICENSE)
- **Original Art & Audio** (`game/assets/`): [CC BY 4.0](ASSETS_LICENSE.md)
- **Third-Party Libraries**: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)
