# Third-Party Notices

**Band** code is licensed under the [MIT License](LICENSE), and original **Band** art/audio under `game/assets/` is licensed under [CC BY 4.0](ASSETS_LICENSE.md).
Below are the third-party software components and libraries used by **Band** and its embedded engine submodule (`engine/`).

---

## 1. Engine (`stbange/engine`) — MIT License
- Upstream: https://github.com/stbange/engine
- Copyright (c) 2026 Stephan Bange
- Licensed under the **MIT License**. Includes embedded shared CC0/MIT assets documented in `engine/assets/shared/catalog.json` and third-party libraries listed below.

## 2. Simple DirectMedia Layer (`SDL3` & `SDL3_net`) — zlib License
- Upstream: https://github.com/libsdl-org/SDL & https://github.com/libsdl-org/SDL_net
- Copyright (C) 1997-2026 Sam Lantinga <slouken@libsdl.org> & Ryan C. Gordon
- Licensed under the **zlib License**.

## 3. BearSSL — MIT License
- Upstream: https://www.bearssl.org/
- Copyright (c) 2016 Thomas Pornin <pornin@bolet.org>
- Licensed under the **MIT License**.

## 4. LuaJIT 2.1, PUC-Rio Lua 5.1.5 & LuaBitOp — MIT License
- LuaJIT: https://luajit.org/ — Copyright (C) 2005-2026 Mike Pall (**MIT License**)
- Lua 5.1.5: https://www.lua.org/ — Copyright (C) 1994-2012 Lua.org, PUC-Rio (**MIT License**)
- LuaBitOp: https://bitop.luajit.org/ — Copyright (C) 2008-2012 Mike Pall (**MIT License**)

## 5. `stb` Single-File Libraries — MIT License
- Upstream: https://github.com/nothings/stb (`stb_image.h`, `stb_image_write.h`, `stb_truetype.h`, `stb_vorbis.c`)
- Copyright (c) 2017 Sean Barrett — used under the **MIT License**.

## 6. `cgltf` & `Nuklear` — MIT License
- `cgltf`: https://github.com/jkuhlmann/cgltf — Copyright (c) 2018-2026 Johannes Kuhlmann (**MIT License**)
- `Nuklear`: https://github.com/Immediate-Mode-UI/Nuklear — Copyright (c) 2016-2026 Micha Mettke and contributors (**MIT License**)

## 7. Platform HTTPS Backends (`libcurl` / WinHTTP / Web `fetch`)
- `libcurl` (Linux / macOS system library): https://curl.se/ — curl/MIT-like License (Copyright (c) 1996-2026 Daniel Stenberg)
- WinHTTP (Windows system API) and browser `fetch()` (Emscripten Web)

## 8. `Ponytail`, `OpenSpec` & `Emscripten` — MIT License
- Ponytail: https://github.com/DietrichGebert/ponytail (**MIT License**)
- OpenSpec: https://github.com/Fission-AI/OpenSpec (**MIT License**)
- Emscripten: https://github.com/emscripten-core/emscripten (**MIT License**)
