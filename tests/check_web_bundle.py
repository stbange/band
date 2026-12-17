#!/usr/bin/env python3
"""Verify the packaged Band Emscripten Web/WebXR bundle statically and in headless Chrome."""

from __future__ import annotations

import argparse
import functools
import http.server
import json
import os
import shutil
import subprocess
import sys
import tempfile
import threading

FATAL_MARKERS = (
    "TypeError:",
    "ReferenceError:",
    "SyntaxError:",
    "RuntimeError:",
    "Aborted(",
    "Load Error:",
    "Boot failed",
    "Step error:",
    "Render error:",
    "[shader] Compile error",
    "[shader] Link error",
    "[render] hdr_fbo incomplete",
)

REQUIRED_HTML_MARKERS = (
    "band.js",
    "manifest.json",
    "immersive-vr",
    "band_web_set_touch",
    "band_web_drop_file",
    "band_web_submit_xr_frame",
)

REQUIRED_MANIFEST_FILES = (
    "game/game.json",
    "game/scripts/main.lua",
    "game/data/providers.json",
    "game/assets/audio/step.ogg",
    "game/assets/audio/sword.ogg",
    "game/assets/audio/manifest.json",
    "game/assets/portraits/presets/brawler/emotions_atlas.png",
    "engine/lua/eng/init.lua",
)


def find_chrome() -> str | None:
    for name in ("google-chrome", "google-chrome-stable", "chromium", "chromium-browser"):
        p = shutil.which(name)
        if p:
            return p
    return None


def run_chrome_case(chrome: str, url: str, out_png: str, label: str, win_size: str, budget_ms: int = 5000) -> bool:
    cmd = [
        chrome,
        "--headless=new",
        "--no-sandbox",
        "--disable-dev-shm-usage",
        "--use-gl=angle",
        "--use-angle=swiftshader",
        "--enable-unsafe-swiftshader",
        "--enable-webgl",
        "--ignore-gpu-blocklist",
        f"--virtual-time-budget={budget_ms}",
        "--enable-logging=stderr",
        f"--window-size={win_size}",
        f"--screenshot={out_png}",
        url,
    ]
    res = subprocess.run(cmd, capture_output=True, text=True, timeout=90)
    for ln in (res.stderr or "").splitlines():
        if "CONSOLE" in ln and any(m in ln for m in FATAL_MARKERS):
            print(f"[WEB FAIL] {label}: {ln}", file=sys.stderr)
            return False
    if not os.path.isfile(out_png) or os.path.getsize(out_png) < 8192:
        print(f"[WEB FAIL] {label}: missing or blank screenshot", file=sys.stderr)
        return False
    print(f"[WEB PASS] {label} rendered cleanly in headless Chrome ({os.path.getsize(out_png)} bytes)")
    return True


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("dist_dir", nargs="?", default="dist")
    ap.add_argument("--static-only", action="store_true", help="Skip WASM & Chrome checks when running without emsdk")
    args = ap.parse_args()

    dist_dir = os.path.abspath(args.dist_dir)
    index_path = os.path.join(dist_dir, "index.html")
    mf_path = os.path.join(dist_dir, "manifest.json")
    noj_path = os.path.join(dist_dir, ".nojekyll")

    for req_p in (index_path, mf_path, noj_path):
        if not os.path.isfile(req_p):
            print(f"[WEB FAIL] Missing required bundle file: {req_p}", file=sys.stderr)
            return 1

    html = open(index_path, encoding="utf-8").read()
    for m in REQUIRED_HTML_MARKERS:
        if m not in html:
            print(f"[WEB FAIL] index.html missing marker '{m}'", file=sys.stderr)
            return 1

    mf = json.load(open(mf_path, encoding="utf-8"))
    files = set(mf.get("files", []))
    for rf in REQUIRED_MANIFEST_FILES:
        if rf not in files:
            print(f"[WEB FAIL] manifest.json missing '{rf}'", file=sys.stderr)
            return 1
    for rel in files:
        fp = os.path.join(dist_dir, rel)
        if not os.path.isfile(fp):
            print(f"[WEB FAIL] Manifest file missing on disk: {fp}", file=sys.stderr)
            return 1

    print(f"[WEB STATIC PASS] {len(files)} unbaked files & HTML/WebXR/Touch markers verified")
    if args.static_only:
        return 0

    for bin_name in ("band.js", "band.wasm"):
        bp = os.path.join(dist_dir, bin_name)
        if not os.path.isfile(bp) or os.path.getsize(bp) < 1024:
            print(f"[WEB FAIL] Missing or invalid {bp}", file=sys.stderr)
            return 1

    chrome = find_chrome()
    if not chrome:
        print("[WEB FAIL] Chrome/Chromium binary required for live WASM smoke test", file=sys.stderr)
        return 1

    handler = functools.partial(http.server.SimpleHTTPRequestHandler, directory=dist_dir)
    srv = http.server.ThreadingHTTPServer(("127.0.0.1", 0), handler)
    port = srv.server_address[1]
    threading.Thread(target=srv.serve_forever, daemon=True).start()

    try:
        with tempfile.TemporaryDirectory() as tmp:
            cases = [
                ("desktop-1280x720", f"http://127.0.0.1:{port}/index.html", "1280,720"),
                ("mobile-touch-390x844", f"http://127.0.0.1:{port}/index.html?touch=1", "390,844"),
            ]
            for label, url, wsz in cases:
                if not run_chrome_case(chrome, url, os.path.join(tmp, f"{label}.png"), label, wsz):
                    return 1
    finally:
        srv.shutdown()

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
