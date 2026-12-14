"""Summarize Dirt Town's periodic cost reports locally, without printing player or connection details."""
import argparse
import re
from pathlib import Path
from statistics import median

# The game writes interval summaries, not individual frames. Use the first value
# of each slash-separated timing and keep CPU and GPU fields separate.
FIELD = re.compile(r"\b(\w+) ([0-9]+(?:\.[0-9]+)?)")
COLUMNS = ("FPS", "Tick ms", "GPU ms", "Scene ms", "Grains ms")


def samples(lines):
    tick = None
    for line in lines:
        if line.startswith("tick cost:"):
            tick = dict(FIELD.findall(line))
        elif line.startswith("gpu cost:") and tick:
            gpu = dict(FIELD.findall(line))
            try:
                yield tuple(map(float, (tick["fps"], tick["tick_ms"], gpu["all_ms"],
                                        gpu["scene_ms"], gpu["grains_ms"])))
            except KeyError:
                pass  # Older or incomplete report
            tick = None


def report(rows):
    if not rows:
        print("No complete tick and GPU cost pairs found.")
        return
    rows.sort()  # FPS first
    count = max(1, len(rows) // 4)
    print(f"{'Interval medians':<18}{'Count':>6}" + "".join(f"{key:>11}" for key in COLUMNS))
    groups = [("All", rows)]
    if len(rows) >= 4:
        groups.extend([("Slowest quarter", rows[:count]), ("Fastest quarter", rows[-count:])])
    for name, group in groups:
        print(f"{name:<18}{len(group):>6}" + "".join(f"{median(col):11.2f}" for col in zip(*group)))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", nargs="+", type=Path)
    for path in parser.parse_args().logs:
        try:
            with path.open(encoding="utf-8", errors="replace") as log:
                print(path.name)
                report(list(samples(log)))
        except OSError as error:
            parser.error(str(error))
