#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Generate normalized 48 kHz mono OGG Vorbis sound effects for Band via ElevenLabs."""

from __future__ import annotations

import argparse
import json
import os
import re
import subprocess
import sys
import tempfile
import urllib.error
import urllib.request
from pathlib import Path

API_URL = "https://api.elevenlabs.io/v1/sound-generation?output_format=mp3_44100_128"
MODEL_PRIMARY = "eleven_text_to_sound_v3"
MODEL_FALLBACK = "eleven_text_to_sound_v2"

# (key, gen_dur_sec, max_dur_sec, prompt_influence, target_peak_db, fade_out_sec, prompt)
SFX_SPECS = [
    ("step",      0.5, 0.42, 0.55,  -9.0, 0.05, "Single crisp heavy leather boot footstep on medieval cobblestone dungeon floor, close realistic foley, dry"),
    ("turn",      0.5, 0.38, 0.55, -12.0, 0.05, "Quick subtle leather armor and cloak pivot rustle, quiet medieval adventurer turning in place, dry foley"),
    ("bump",      0.6, 0.55, 0.55,  -5.0, 0.06, "Dull solid thud of armored shoulder bumping into a heavy stone dungeon wall, short medieval foley"),
    ("sword",     0.8, 0.75, 0.50,  -2.0, 0.08, "Sharp medieval steel broadsword slash through air followed by crisp metallic clash impact, RPG combat"),
    ("bow",       0.8, 0.75, 0.50,  -3.0, 0.08, "Tense wooden longbow string release twang and swift feathered arrow whoosh, realistic medieval combat"),
    ("spell",     1.2, 1.15, 0.45,  -2.0, 0.12, "Mystical arcane elemental spell cast with crystalline shimmer and crackling flame energy burst, fantasy RPG"),
    ("potion",    1.0, 0.95, 0.50,  -4.0, 0.10, "Glass potion bottle uncork pop followed by refreshing liquid gulp and faint magical healing chime"),
    ("guard",     0.7, 0.65, 0.50,  -4.0, 0.07, "Sturdy steel heater shield raised into defensive brace with crisp metallic ring and leather strap snap"),
    ("enemy_hit", 0.8, 0.75, 0.50,  -2.0, 0.08, "Heavy fierce monster claw swipe and armored impact thud, visceral medieval fantasy RPG hit"),
    ("portal",    1.4, 1.35, 0.45,  -3.0, 0.15, "Ethereal stone archway magical portal transition with shimmering harmonic chime and swirling air whoosh"),
    ("camp",      1.4, 1.35, 0.45,  -4.0, 0.15, "Warm crackling medieval tavern hearth fire with a gentle resonant acoustic lute chord, cozy camp rest"),
    ("gold",      0.9, 0.85, 0.50,  -4.0, 0.09, "Handful of heavy medieval gold coins clinking and pouring into a leather pouch, realistic foley"),
    ("victory",   1.8, 1.75, 0.45,  -2.0, 0.18, "Short triumphant medieval fantasy RPG victory fanfare sting with warm brass horn and bright harp chord"),
    ("defeat",    1.8, 1.75, 0.45,  -3.0, 0.18, "Somber low medieval war horn and deep muffled stone bell toll signaling party defeat, dark fantasy"),
]


def get_api_key() -> str:
    key = (os.environ.get("ELEVENLABS_RAW_API_KEY") or os.environ.get("ELEVENLABS_API_KEY") or "").strip()
    if not key:
        raise RuntimeError("Missing ELEVENLABS_RAW_API_KEY or ELEVENLABS_API_KEY in environment.")
    return key


def request_sound_bytes(api_key: str, prompt: str, gen_dur: float, influence: float, model_id: str) -> bytes:
    payload = json.dumps({
        "text": prompt,
        "duration_seconds": gen_dur,
        "prompt_influence": influence,
        "model_id": model_id,
    }).encode("utf-8")
    req = urllib.request.Request(
        API_URL,
        data=payload,
        method="POST",
        headers={
            "xi-api-key": api_key,
            "Content-Type": "application/json",
            "Accept": "audio/mpeg",
        },
    )
    with urllib.request.urlopen(req, timeout=60) as resp:
        return resp.read()


def call_elevenlabs(api_key: str, prompt: str, gen_dur: float, influence: float, preferred_model: str) -> tuple[bytes, str]:
    try:
        return request_sound_bytes(api_key, prompt, gen_dur, influence, preferred_model), preferred_model
    except urllib.error.HTTPError as exc:
        body = exc.read().decode("utf-8", errors="replace")
        low = body.lower()
        if (
            preferred_model == MODEL_PRIMARY
            and exc.code in (400, 404, 422)
            and any(tok in low for tok in ("model", "unknown", "access"))
        ):
            print(f"[INFO] {MODEL_PRIMARY} unavailable ({exc.code}); falling back to {MODEL_FALLBACK}.", flush=True)
            data = request_sound_bytes(api_key, prompt, gen_dur, influence, MODEL_FALLBACK)
            return data, MODEL_FALLBACK
        raise RuntimeError(f"ElevenLabs API HTTP {exc.code}: {body[:240]}") from exc


def probe_audio(path: Path) -> dict:
    cmd = [
        "ffprobe", "-v", "error",
        "-select_streams", "a:0",
        "-show_entries", "stream=codec_name,sample_rate,channels",
        "-show_entries", "format=duration,size",
        "-of", "json",
        str(path),
    ]
    res = subprocess.run(cmd, check=True, capture_output=True, text=True)
    info = json.loads(res.stdout)
    streams = info.get("streams") or []
    fmt = info.get("format") or {}
    if not streams:
        raise RuntimeError(f"No audio stream found in {path}")
    st = streams[0]
    return {
        "codec_name": str(st.get("codec_name", "")),
        "sample_rate": int(st.get("sample_rate", 0)),
        "channels": int(st.get("channels", 0)),
        "duration_sec": float(fmt.get("duration", 0.0)),
        "bytes": path.stat().st_size,
    }


def measure_max_volume_db(path: Path) -> float:
    cmd = ["ffmpeg", "-hide_banner", "-nostats", "-i", str(path), "-af", "volumedetect", "-f", "null", "-"]
    res = subprocess.run(cmd, check=True, capture_output=True, text=True)
    text = (res.stderr or "") + "\n" + (res.stdout or "")
    m = re.search(r"max_volume:\s*(-?[0-9]+(?:\.[0-9]+)?)\s*dB", text)
    if not m:
        raise RuntimeError(f"Could not parse max_volume from ffmpeg volumedetect output for {path}")
    return float(m.group(1))


def transcode_and_normalize(mp3_bytes: bytes, out_ogg: Path, max_dur: float, target_peak_db: float, fade_out: float) -> dict:
    with tempfile.TemporaryDirectory() as tmpdir:
        tmp = Path(tmpdir)
        src_mp3 = tmp / "raw.mp3"
        tmp_wav = tmp / "trimmed.wav"
        src_mp3.write_bytes(mp3_bytes)

        subprocess.run(
            [
                "ffmpeg", "-y", "-v", "error",
                "-i", str(src_mp3),
                "-af", f"silenceremove=start_periods=1:start_silence=0.01:start_threshold=-42dB,atrim=0:{max_dur:.4f}",
                "-ar", "48000", "-ac", "1", "-c:a", "pcm_s16le",
                str(tmp_wav),
            ],
            check=True,
        )

        wav_info = probe_audio(tmp_wav)
        if wav_info["duration_sec"] < 0.15:
            subprocess.run(
                [
                    "ffmpeg", "-y", "-v", "error",
                    "-i", str(src_mp3),
                    "-af", f"atrim=0:{max_dur:.4f}",
                    "-ar", "48000", "-ac", "1", "-c:a", "pcm_s16le",
                    str(tmp_wav),
                ],
                check=True,
            )
            wav_info = probe_audio(tmp_wav)

        dur = wav_info["duration_sec"]
        max_vol = measure_max_volume_db(tmp_wav)
        gain_db = max(-24.0, min(24.0, target_peak_db - max_vol))
        fade_d = min(fade_out, max(0.02, dur * 0.45))
        fade_start = max(0.02, dur - fade_d)

        out_ogg.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run(
            [
                "ffmpeg", "-y", "-v", "error",
                "-i", str(tmp_wav),
                "-af", f"volume={gain_db:.3f}dB,afade=t=in:st=0:d=0.005,afade=t=out:st={fade_start:.4f}:d={fade_d:.4f}",
                "-ar", "48000", "-ac", "1", "-c:a", "libvorbis", "-q:a", "4",
                str(out_ogg),
            ],
            check=True,
        )

    return verify_ogg(out_ogg)


def verify_ogg(out_ogg: Path) -> dict:
    info = probe_audio(out_ogg)
    if info["codec_name"] != "vorbis":
        raise RuntimeError(f"{out_ogg}: expected vorbis, got {info['codec_name']}")
    if info["sample_rate"] != 48000:
        raise RuntimeError(f"{out_ogg}: expected 48000 Hz, got {info['sample_rate']}")
    if info["channels"] != 1:
        raise RuntimeError(f"{out_ogg}: expected 1 channel, got {info['channels']}")
    if info["duration_sec"] < 0.15:
        raise RuntimeError(f"{out_ogg}: duration too short ({info['duration_sec']:.3f}s)")
    if info["bytes"] < 2048:
        raise RuntimeError(f"{out_ogg}: file size too small ({info['bytes']} bytes)")
    max_vol = measure_max_volume_db(out_ogg)
    if max_vol <= -30.0:
        raise RuntimeError(f"{out_ogg}: peak volume too quiet ({max_vol:.2f} dB)")
    info["peak_db"] = round(max_vol, 2)
    return info


def main() -> int:
    ap = argparse.ArgumentParser(description="Generate Band 48kHz mono OGG SFX using ElevenLabs.")
    ap.add_argument("--force", action="store_true", help="Regenerate even if target .ogg already exists.")
    ap.add_argument("--only", default="", help="Comma-separated list of SFX keys to generate.")
    args = ap.parse_args()

    root = Path(__file__).resolve().parent.parent
    audio_dir = root / "game" / "assets" / "audio"
    manifest_path = audio_dir / "manifest.json"
    audio_dir.mkdir(parents=True, exist_ok=True)

    existing_models: dict[str, str] = {}
    if manifest_path.is_file():
        try:
            old = json.loads(manifest_path.read_text(encoding="utf-8"))
            for item in old.get("clips", []):
                if isinstance(item, dict) and item.get("key") and item.get("model"):
                    existing_models[str(item["key"])] = str(item["model"])
        except Exception:
            pass

    only_set = {k.strip() for k in args.only.split(",") if k.strip()}
    api_key = ""
    working_model = MODEL_PRIMARY

    clips_meta = []
    for key, gen_dur, max_dur, influence, peak_db, fade_out, prompt in SFX_SPECS:
        out_ogg = audio_dir / f"{key}.ogg"
        should_gen = (not only_set or key in only_set) and (args.force or not out_ogg.is_file())
        if should_gen:
            if not api_key:
                api_key = get_api_key()
            mp3_bytes, used_model = call_elevenlabs(api_key, prompt, gen_dur, influence, working_model)
            working_model = used_model
            stats = transcode_and_normalize(mp3_bytes, out_ogg, max_dur, peak_db, fade_out)
            model_name = used_model
            print(
                f"[GEN] {key}.ogg ({stats['duration_sec']:.2f}s, {stats['bytes']} B, peak {stats['peak_db']} dB, model={model_name})",
                flush=True,
            )
        elif out_ogg.is_file():
            stats = verify_ogg(out_ogg)
            model_name = existing_models.get(key, working_model)
            print(
                f"[KEEP] {key}.ogg ({stats['duration_sec']:.2f}s, {stats['bytes']} B, peak {stats['peak_db']} dB)",
                flush=True,
            )
        else:
            continue

        clips_meta.append({
            "key": key,
            "file": f"game/assets/audio/{key}.ogg",
            "duration_sec": round(stats["duration_sec"], 3),
            "sample_rate": stats["sample_rate"],
            "channels": stats["channels"],
            "bytes": stats["bytes"],
            "model": model_name,
            "prompt": prompt,
        })

    manifest = {
        "license": "CC BY 4.0",
        "generator": "ElevenLabs Sound Generation API",
        "clips": clips_meta,
    }
    manifest_path.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print(f"[DONE] Wrote {len(clips_meta)} clip entries to {manifest_path.relative_to(root)}", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
