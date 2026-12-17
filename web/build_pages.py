#!/usr/bin/env python3
"""Package Band Emscripten WASM build + unbaked engine/game files into a static Pages bundle."""

from __future__ import annotations

import argparse
import json
import os
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ENGINE_ROOT = os.path.join(ROOT, "engine")


def list_rel_files(base_root: str, rel_dir: str, out_prefix: str = "") -> list[tuple[str, str]]:
    out: list[tuple[str, str]] = []
    abs_dir = os.path.join(base_root, rel_dir)
    if not os.path.isdir(abs_dir):
        return out
    for dp, dns, fns in os.walk(abs_dir):
        dns[:] = [d for d in sorted(dns) if d not in ("saves", "user_saves", "__pycache__")]
        for fn in sorted(fns):
            if fn.endswith((".engsave", ".tmp.png", ".pyc")):
                continue
            full = os.path.join(dp, fn)
            rel_src = os.path.relpath(full, base_root).replace("\\", "/")
            rel_dst = f"{out_prefix}/{rel_src}" if out_prefix else rel_src
            out.append((rel_src, rel_dst))
    return out


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--wasm-dir", default=os.path.join(ROOT, "build-web"))
    ap.add_argument("--band-bin", default="", help="Optional native band binary to capture preview.png")
    ap.add_argument("--out-dir", default=os.path.join(ROOT, "dist"))
    ap.add_argument("--allow-missing-wasm", action="store_true", help="Allow packaging without band.js/band.wasm for dry-run checks")
    args = ap.parse_args()

    out_dir = os.path.abspath(args.out_dir)
    if os.path.exists(out_dir):
        shutil.rmtree(out_dir)
    os.makedirs(out_dir, exist_ok=True)

    # 1. Copy compiled Emscripten binaries & custom Band shell
    for fn in ("band.js", "band.wasm", "band.data"):
        src = os.path.join(args.wasm_dir, fn)
        if os.path.isfile(src):
            shutil.copy2(src, os.path.join(out_dir, fn))
        elif fn in ("band.js", "band.wasm") and not args.allow_missing_wasm:
            print(f"[FAIL] Missing Emscripten output: {src}", file=sys.stderr)
            return 1

    shutil.copy2(os.path.join(ROOT, "web", "shell_band.html"), os.path.join(out_dir, "index.html"))
    with open(os.path.join(out_dir, ".nojekyll"), "w", encoding="utf-8") as f:
        f.write("")

    # 2. Copy shared unbaked runtime files from engine/ -> dist/engine/... and game/ -> dist/game/...
    engine_pairs = (
        list_rel_files(ENGINE_ROOT, "shaders", "engine")
        + list_rel_files(ENGINE_ROOT, "lua/eng", "engine")
        + list_rel_files(ENGINE_ROOT, "assets/shared", "engine")
    )
    game_pairs = list_rel_files(ROOT, "game", "")

    manifest_files: list[str] = []
    for rel_src, rel_dst in engine_pairs:
        dst = os.path.join(out_dir, rel_dst)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copy2(os.path.join(ENGINE_ROOT, rel_src), dst)
        manifest_files.append(rel_dst)

    for rel_src, rel_dst in game_pairs:
        dst = os.path.join(out_dir, rel_dst)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copy2(os.path.join(ROOT, rel_src), dst)
        manifest_files.append(rel_dst)

    # 3. Emit manifest.json for Web VFS streaming
    with open(os.path.join(ROOT, "game", "game.json"), "r", encoding="utf-8") as gf:
        meta = json.load(gf)
    manifest = {
        "id": meta.get("id", "band"),
        "title": meta.get("title", "Band"),
        "description": meta.get("description", ""),
        "touch_preset": meta.get("touch_preset", "dpad_buttons"),
        "xr_mode": meta.get("xr_mode", "first_person"),
        "repo_root": "/engine",
        "game_dir": "/game",
        "files": manifest_files,
    }
    with open(os.path.join(out_dir, "manifest.json"), "w", encoding="utf-8") as mf:
        json.dump(manifest, mf, separators=(",", ":"))

    if args.band_bin and os.path.isfile(args.band_bin):
        preview = os.path.join(out_dir, "preview.png")
        cmd = [args.band_bin, "--repo-root", "engine", "--game", "game", "--frames", "10", "--screenshot", preview]
        if not os.environ.get("DISPLAY"):
            cmd.append("--headless")
        subprocess.run(cmd, cwd=ROOT, check=False)

    print(f"[PACKAGED] Band Web bundle -> {out_dir} ({len(manifest_files)} unbaked files)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
