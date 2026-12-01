"""Check the foe gauge through both color boundaries in the first Gauntlet fight."""
from pathlib import Path
import argparse
import re

import numpy as np
from PIL import Image


def check(log, frames):
    text = log.read_text()
    if "level-one gauntlet 1/3 cpu=Axel (Boss) level=1 exp=0 hp=20,24" not in text:
        raise ValueError("expected the opening Gauntlet fight with 24 HP Axel")
    events = []
    present = None
    for line in text.splitlines():
        event = re.search(r"event damage #\d+ present=(\d+)", line)
        if event:
            present = int(event[1])
        hit = re.fullmatch(r"arena damage target=1 amount=4 remaining=(\d+)", line)
        if hit and present is not None:
            events.append((present, int(hit[1])))
    if [hp for _, hp in events] != [20, 16, 12, 8, 4, 0]:
        raise ValueError(f"unexpected damage sequence {events}")
    if text.find("arena round 1 finished") < text.find("arena damage target=1 amount=4 remaining=0"):
        raise ValueError("fight ended early or result is missing")

    images = sorted((int(p.stem.split("-")[-1]), p) for p in frames.glob("frame-*.ppm"))
    samples = [(events[0][0] - 5, 24), *events]
    palette = [(88, 206, 8), (249, 140, 34), (238, 73, 56)]
    for i, (event, hp) in enumerate(samples):
        deadline = samples[i + 1][0] if i + 1 < len(samples) else event + 6
        sample = next(((n, p) for n, p in images if event + 2 <= n < deadline), None)
        if sample is None:
            raise ValueError(f"missing frame for {hp} HP")
        n, path = sample
        with Image.open(path) as image:
            rgb = np.asarray(image.convert("RGB"))
        top = rgb[:rgb.shape[0] // 2]
        if i == 0:
            mask = (top == palette[0]).all(axis=2)
            rows, ends = np.nonzero(np.diff(np.pad(mask, ((0, 0), (1, 1))), axis=1))
            widths = ends[1::2] - ends[::2]
            if widths.max(initial=0) < 16:
                raise ValueError("full foe bar missing")
            index = widths.argmax()
            row, left, track = rows[2*index], ends[2*index], widths[index]
            search = slice(max(0, row - 32), min(len(top), row + 33))
            full = (top[search, left:left + track] == palette[0]).all(axis=2)
            full_rows = full.all(axis=1)
        for tier, color in enumerate(palette):
            active = hp > 0 and tier == (24 - hp) // 8
            fill = ((hp - 1) % 8 + 1) * track // 8 if active else 0
            region = (top[search, left:left + track] == color).all(axis=2)
            expected = full_rows[:, None] & (np.arange(track) < fill)
            if not np.array_equal(region, expected):
                raise ValueError(f"wrong tier {tier} fill at {hp} HP on present {n}")
        print(f"present {n}: foe {hp}/24, track {track}px")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("frames", type=Path)
    args = parser.parse_args()
    check(args.log, args.frames)
