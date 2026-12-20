"""Extract and decode all 29 embedded real-recorded audio clips from the original
kairos-fps-western repo (CC0 1.0 firearms/AWM/knives/tactical + Jiahao Cantonese radio voices)
into a single zero-dependency 32 kHz mono 16-bit PCM binary bank:
    Content/Frontier/Audio/FrontierSfxBank.bin

Binary format ("FSX1"):
    char   Magic[4]    = "FSX1"
    uint32 Version     = 1
    uint32 SampleRate  = 32000
    uint32 ClipCount   = N
    For each clip i in 0..N-1:
        char   Name[32]    (null-padded ASCII key, e.g. "awm_shot", "knife_clack")
        uint32 ByteLength  (even, 2 bytes per int16 mono sample)
        uint8  PCM[ByteLength] (signed 16-bit little-endian PCM @ 32 kHz)
"""
import base64
import json
import re
import shutil
import struct
import subprocess
import tempfile
import wave
from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parents[1]
WEB_GAME_DIR = PROJECT_ROOT.parent.parent / "src" / "game"
OUT_BIN = PROJECT_ROOT / "Content" / "Frontier" / "Audio" / "FrontierSfxBank.bin"
OUT_REPORT = PROJECT_ROOT / "Saved" / "Plaza" / "sfx_bank_report.json"

TARGET_SAMPLE_RATE = 32000

# (source_ts_filename, [(ts_key, bank_clip_name), ...])
SOURCES = [
    ("awmSfxCc0.ts", [
        ("shot", "awm_shot"),
        ("bolt", "awm_bolt"),
    ]),
    ("gunSfxCc0.ts", [
        ("carbine", "gun_carbine"),
        ("twin", "gun_twin"),
        ("scatter", "gun_scatter"),
        ("rail", "gun_rail"),
        ("sidearm", "gun_sidearm"),
        ("seeker", "gun_seeker"),
        ("reloadRifle", "reload_rifle"),
        ("reloadPistol", "reload_pistol"),
    ]),
    ("knifeSfxCc0.ts", [
        ("drawSteel", "knife_draw_steel"),
        ("unsheathe", "knife_unsheathe"),
        ("bladeZing", "knife_blade_zing"),
        ("latch", "knife_latch"),
        ("clack", "knife_clack"),
        ("steelRing", "knife_steel_ring"),
        ("swishFast", "knife_swish_fast"),
        ("swishHeavy", "knife_swish_heavy"),
        ("slice", "knife_slice"),
    ]),
    ("tacticalSfxCc0.ts", [
        ("throwWhoosh", "tac_throw_whoosh"),
        ("magClamp", "tac_mag_clamp"),
        ("clackerClick", "tac_clacker_click"),
        ("tailSwitch", "tac_tail_switch"),
        ("strobeSwitch", "tac_strobe_switch"),
        ("blastPunch", "tac_blast_punch"),
        ("blastDebris", "tac_blast_debris"),
    ]),
    ("jiahaoVoices.ts", [
        ("jet", "voice_jet"),
        ("kill", "voice_kill"),
        ("wipe", "voice_wipe"),
    ]),
]


def find_ffmpeg() -> str:
    exe = shutil.which("ffmpeg")
    if exe:
        return exe
    try:
        from imageio_ffmpeg import get_ffmpeg_exe
        return get_ffmpeg_exe()
    except Exception:
        pass
    for candidate in [
        Path(r"D:\JianyingPro\11.7.0.14652\ffmpeg.exe"),
        Path(r"D:\Local\oopz\ffmpeg.exe"),
    ]:
        if candidate.exists():
            return str(candidate)
    raise RuntimeError("No ffmpeg binary found (install imageio-ffmpeg or add ffmpeg to PATH)")


def trim_leading_silence(pcm: bytes, threshold: int = 120) -> bytes:
    """Trim encoder lead-in zeros while preserving a 2-sample onset ramp."""
    count = len(pcm) // 2
    samples = struct.unpack(f"<{count}h", pcm)
    first = 0
    for i, s in enumerate(samples):
        if abs(s) >= threshold:
            first = max(0, i - 16)
            break
    if first > 0 and first < count - 64:
        return pcm[first * 2:]
    return pcm


def peak_rms(pcm: bytes):
    count = len(pcm) // 2
    if count == 0:
        return 0.0, 0.0
    samples = struct.unpack(f"<{count}h", pcm)
    peak = max(abs(s) for s in samples) / 32768.0
    rms = (sum(s * s for s in samples) / count) ** 0.5 / 32768.0
    return round(peak, 4), round(rms, 4)


def decode_embedded_mp3(b64_str: str, clip_name: str) -> bytes:
    """Decode embedded base64 MP3, repairing excess trailing LAME 'V' padding if present."""
    try:
        return base64.b64decode(b64_str, validate=True)
    except Exception:
        # Handle known corrupted trailing LAME 0x55 ('V') padding run (e.g. blastDebris 4270 vs 4092 b64 chars)
        prefix = base64.b64decode(b64_str[: (len(b64_str) // 4) * 4 - 4], validate=False)
        info_pos = prefix.find(b"Info")
        if prefix.startswith(b"ID3") and info_pos > 0 and info_pos + 16 <= len(prefix):
            id3_tot = 10 + ((prefix[6] << 21) | (prefix[7] << 14) | (prefix[8] << 7) | prefix[9])
            _, _frames, nbytes = struct.unpack(">III", prefix[info_pos + 4 : info_pos + 16])
            expected_bytes = id3_tot + nbytes
            if 100 < expected_bytes < len(prefix):
                repaired = prefix[:expected_bytes]
                print(f"  [REPAIRED] {clip_name}: trimmed excess LAME padding to exact ID3+Info size {expected_bytes} B")
                return repaired
        raise


def main():
    ffmpeg = find_ffmpeg()
    print(f"Using ffmpeg: {ffmpeg}")
    clips = []
    report = {"sample_rate": TARGET_SAMPLE_RATE, "clips": {}}

    with tempfile.TemporaryDirectory() as scratch:
        src_mp3 = Path(scratch) / "in.mp3"
        dst_wav = Path(scratch) / "out.wav"
        for filename, entries in SOURCES:
            ts_path = WEB_GAME_DIR / filename
            if not ts_path.exists():
                raise FileNotFoundError(f"Missing original audio TS file: {ts_path}")
            text = ts_path.read_text(encoding="utf-8")
            for ts_key, bank_name in entries:
                match = re.search(rf"""\b{re.escape(ts_key)}\s*:\s*['"]([A-Za-z0-9+/=]+)['"]""", text)
                if not match:
                    raise ValueError(f"Missing embedded base64 clip '{ts_key}' in {filename}")
                mp3_bytes = decode_embedded_mp3(match.group(1), bank_name)
                src_mp3.write_bytes(mp3_bytes)
                subprocess.run(
                    [
                        ffmpeg,
                        "-v", "error",
                        "-y",
                        "-i", str(src_mp3),
                        "-ac", "1",
                        "-ar", str(TARGET_SAMPLE_RATE),
                        "-c:a", "pcm_s16le",
                        str(dst_wav),
                    ],
                    check=True,
                )
                with wave.open(str(dst_wav), "rb") as w:
                    assert w.getnchannels() == 1
                    assert w.getsampwidth() == 2
                    assert w.getframerate() == TARGET_SAMPLE_RATE
                    pcm = w.readframes(w.getnframes())
                if not bank_name.startswith("voice_"):
                    pcm = trim_leading_silence(pcm)
                if len(pcm) < 64:
                    raise ValueError(f"Decoded clip '{bank_name}' is unexpectedly empty")
                dur_sec = round((len(pcm) / 2) / TARGET_SAMPLE_RATE, 3)
                peak, rms = peak_rms(pcm)
                clips.append((bank_name, pcm))
                report["clips"][bank_name] = {
                    "source": f"{filename}:{ts_key}",
                    "bytes": len(pcm),
                    "duration_sec": dur_sec,
                    "peak": peak,
                    "rms": rms,
                }
                print(f"  [OK] {bank_name:20s} {dur_sec:5.3f}s  {len(pcm):6d} B  peak={peak:.3f} rms={rms:.3f}")

    OUT_BIN.parent.mkdir(parents=True, exist_ok=True)
    with OUT_BIN.open("wb") as f:
        f.write(b"FSX1")
        f.write(struct.pack("<III", 1, TARGET_SAMPLE_RATE, len(clips)))
        for name, pcm in clips:
            raw_name = name.encode("ascii")
            assert len(raw_name) < 32, f"Clip name too long: {name}"
            f.write(raw_name.ljust(32, b"\x00"))
            f.write(struct.pack("<I", len(pcm)))
            f.write(pcm)

    total_bytes = OUT_BIN.stat().st_size
    report["total_clips"] = len(clips)
    report["bank_bytes"] = total_bytes
    OUT_REPORT.parent.mkdir(parents=True, exist_ok=True)
    OUT_REPORT.write_text(json.dumps(report, indent=2, ensure_ascii=False), encoding="utf-8")
    print(f"Wrote {OUT_BIN} ({len(clips)} clips, {total_bytes:,} bytes)")


if __name__ == "__main__":
    main()
