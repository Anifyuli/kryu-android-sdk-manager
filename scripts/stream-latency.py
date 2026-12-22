#!/usr/bin/env python3
"""Watch Kryu's screen-stream latency live.

Starts Kryu with KRYU_STREAM_STATS=1 and prints its once-per-second
statistics while you use Show Screen / Pop Out. Ctrl+C prints a summary.

    python3 scripts/stream-latency.py [path/to/kryu-android-sdk-manager]

Columns (milliseconds):
  fps      frames that reached the screen in that second
  decode   bytes arrived from adb -> frame ready (queue, H.264 decode, RGB)
  display  bytes arrived -> frame on screen (avg / max)
  input    touch or key sent -> next video frame arrives: the phone's
           response, including its encoder and USB/Wi-Fi transfer
"""
import os
import re
import signal
import statistics
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
binary = sys.argv[1] if len(sys.argv) > 1 else str(ROOT / "build" / "kryu-android-sdk-manager")
if not os.access(binary, os.X_OK):
    sys.exit(f"Kryu binary not found: {binary}\nBuild it first (ninja -C build) or pass its path.")

LINE = re.compile(r"^KRYU-STATS (.*)$")
samples = {"fps": [], "decode": [], "display": [], "display_max": [], "input": []}


def num(v):
    x = float(v)
    return None if x < 0 else x


def cell(v, width=7):
    return f"{v:{width}.1f}" if v is not None else " " * (width - 1) + "-"


def summary():
    print("\nSummary (seconds with frames only)")
    for key, label in [("fps", "fps"), ("decode", "decode ms"), ("display", "display ms"),
                       ("display_max", "display max"), ("input", "input->frame ms")]:
        xs = samples[key]
        if not xs:
            print(f"  {label:16} no data")
            continue
        xs = sorted(xs)
        p95 = xs[min(len(xs) - 1, int(len(xs) * 0.95))]
        print(f"  {label:16} avg {statistics.mean(xs):7.1f}   p95 {p95:7.1f}   max {xs[-1]:7.1f}   (n={len(xs)})")


env = dict(os.environ, KRYU_STREAM_STATS="1")
proc = subprocess.Popen([binary], env=env, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, bufsize=1)
print("Kryu started. Open Devices > Show Screen or Pop Out; Ctrl+C to stop.\n")
print(f"{'device':>12} {'fps':>5} {'decode':>7} {'display':>7} {'max':>7} {'input':>7}")
try:
    for line in proc.stdout:
        m = LINE.match(line.strip())
        if not m:
            continue
        f = dict(kv.split("=", 1) for kv in m.group(1).split())
        fps = int(f["fps"])
        decode, display = num(f["decode_avg"]), num(f["display_avg"])
        dmax, inp = num(f["display_max"]), num(f["input_avg"])
        if fps:
            samples["fps"].append(fps)
            samples["display_max"].append(dmax or 0)
        for key, v in [("decode", decode), ("display", display), ("input", inp)]:
            if v is not None:
                samples[key].append(v)
        print(f"{f['serial'][:12]:>12} {fps:5d} {cell(decode)} {cell(display)} {cell(dmax if fps else None)} {cell(inp)}")
except KeyboardInterrupt:
    pass
finally:
    if proc.poll() is None:
        proc.send_signal(signal.SIGTERM)
        try:
            proc.wait(timeout=5)
        except subprocess.TimeoutExpired:
            proc.kill()
    summary()
