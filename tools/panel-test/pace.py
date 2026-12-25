"""Read presentation timestamps for two Twinleaf surfaces using the local Android SDK."""
import argparse
import os
from pathlib import Path
import re
import statistics
import subprocess
import time

cli = argparse.ArgumentParser()
cli.add_argument("serial", help="adb device serial")
cli.add_argument("--seconds", type=int, default=20)
cli.add_argument("--layers", nargs=2, help="explicit host and peer SurfaceFlinger layer names")
args = cli.parse_args()
adb = Path(os.environ["ANDROID_HOME"]) / "platform-tools" / ("adb.exe" if os.name == "nt" else "adb")

def shell(command):
    # ADB occasionally reconnects during long runs. Only accept a recovery
    # if SurfaceFlinger still has overlapping timestamps for each layer.
    for attempt in range(3):
        try:
            raw = subprocess.check_output([adb, "-s", args.serial, "shell", command], text=True,
                                          stderr=subprocess.PIPE, timeout=8)
            return raw.splitlines()
        except (subprocess.CalledProcessError, subprocess.TimeoutExpired) as error:
            if attempt == 2:
                raise SystemExit(f"ADB unavailable. No result for this run. {error}")
            print("Retrying ADB sample...")
            time.sleep(.25)

layers = args.layers or [name for name in shell("dumpsys SurfaceFlinger --list")
                         if re.fullmatch(r"SurfaceView\[(?:io.github.aquabender.twinleaf.dev/.*EmulatorActivity)?\]\(BLAST\)#\d+", name)]
if len(layers) != 2 or (not args.layers and sum("EmulatorActivity" in name for name in layers) != 1):
    cli.error("Open a dual-screen scene, check dumpsys SurfaceFlinger --list and specify --layers if needed")
if not args.layers:
    layers.sort(key=lambda name: "EmulatorActivity" not in name)
if args.seconds < 3 or not all(re.fullmatch(r"[\w.\[\]/() #:-]+", layer) for layer in layers):
    cli.error("Use at least three seconds and simple SurfaceView names")

def samples(layer):
    stamps = set()
    for row in shell("dumpsys SurfaceFlinger --latency '" + layer + "'"):
        parts = row.split()
        if len(parts) == 3 and parts[1].isdigit():
            stamp = int(parts[1])
            if 0 < stamp < 2**63-1:
                stamps.add(stamp)
    return stamps

print("Sampling Android presentation intervals. These are not emulation speed or touch latency.")
previous = [samples(layer) for layer in layers]
before = [max(stamps, default=0) for stamps in previous]
measured = [set(), set()]
end = time.monotonic() + args.seconds
while time.monotonic() < end:
    time.sleep(.65)
    for i, layer in enumerate(layers):
        batch = samples(layer)
        if not batch or (previous[i] and previous[i].isdisjoint(batch)):
            raise SystemExit("Surface history lost. Restart the sample with stable layers and ADB.")
        previous[i] = batch
        measured[i].update(t for t in batch if t > before[i])
for name, stamps in zip(("host", "peer"), measured):
    ordered = sorted(stamps)
    intervals = [(b-a)/1e6 for a,b in zip(ordered, ordered[1:])]
    if len(intervals) < 2:
        raise SystemExit(f"{name} timestamps unavailable. Check layers and device support.")
    p95 = statistics.quantiles(intervals, n=100, method="inclusive")[94]
    print(f"{name} n={len(intervals)} mean={statistics.mean(intervals):.2f} ms median={statistics.median(intervals):.2f} ms p95={p95:.2f} ms")
