"""Actual round trip through the bundled tools with self-generated silent audio."""
from pathlib import Path
import json
import os
import subprocess
import sys
import tempfile
import wave

tools = Path(sys.argv[1]).resolve()
ext = ".exe" if os.name == "nt" else ""

def call(name, *args):
    return subprocess.run([str(tools / (name + ext)), *map(str, args)],
                          check=True, capture_output=True, text=True, encoding="utf-8", errors="replace")

with tempfile.TemporaryDirectory(prefix="oadec-gui-smoke-") as work:
    root = Path(work)
    source = root / "source with spaces.wav"
    with wave.open(str(source), "wb") as f:
        f.setnchannels(2)
        f.setsampwidth(2)
        f.setframerate(48000)
        f.writeframes(b"\0" * 2 * 2 * 24000)
    movie = root / "source.mkv"
    bitstream = root / "selected.ec3"
    output = root / "decoded.wav"
    report = root / "report.json"
    version = call("oadec", "--version").stdout.strip()
    print(version)
    assert "0.22.0" in version
    assert "--reconstruct-bed" in call("oadec", "decode", "--help").stdout
    print(call("ffmpeg", "-version").stdout.splitlines()[0])
    print(call("ffprobe", "-version").stdout.splitlines()[0])
    call("ffmpeg", "-nostdin", "-hide_banner", "-loglevel", "error", "-i", source,
         "-c:a", "eac3", "-b:a", "192k", movie)
    probe = json.loads(call("ffprobe", "-v", "error", "-show_streams", "-of", "json", movie).stdout)
    stream = next(s for s in probe["streams"] if s["codec_name"] == "eac3")
    call("ffmpeg", "-nostdin", "-hide_banner", "-loglevel", "error", "-n", "-i", movie,
         "-map", f"0:{stream['index']}", "-c:a", "copy", "-f", "eac3", bitstream)
    call("oadec", "info", bitstream)
    result = call("oadec", "decode", bitstream, "--format", "wav", "--sample-format", "s24",
                  "--bext", "--events", "-", "--report", report, "-o", output)
    events = [json.loads(line) for line in result.stdout.splitlines() if line.strip()]
    assert any(e.get("type") == "finish" for e in events), "missing terminal decoder event"
    assert report.is_file() and output.stat().st_size > 44, "missing PCM/report"
    decoded = json.loads(call("ffprobe", "-v", "error", "-show_streams", "-of", "json", output).stdout)
    assert decoded["streams"][0]["codec_name"] == "pcm_s24le", decoded
    assert decoded["streams"][0]["channels"] == 2, decoded
    assert decoded["streams"][0]["sample_rate"] == "48000", decoded
    print("Bundled decoder/demuxer/probe round trip passed")
