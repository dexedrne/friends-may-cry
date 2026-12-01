"""Compare native Riku Practice damage events with the actual rendered HP bars."""
import argparse
from pathlib import Path
import re

import numpy as np
from PIL import Image


def bar_widths(path):
    with Image.open(path) as image:
        rgb = np.asarray(image.convert("RGB"))
    live = (rgb == (88, 206, 8)).all(axis=2)
    widths = []
    for half in np.array_split(live, 2):
        # Find the longest uninterrupted green strip in each half of the frame.
        _, x = np.nonzero(np.diff(np.pad(half, ((0, 0), (1, 1))), axis=1))
        widths.append(int((x[1::2] - x[::2]).max(initial=0)))
    return widths


def check(log, frames):
    text = log.read_text()
    if "practice player=Riku cpu=Roxas level=4 infinite=0 hp=360,360" not in text:
        raise ValueError("expected the 360 HP Riku versus Roxas combo-dummy replay")
    if not re.search(r"route: step \d+/\d+ .*?`@expect not arena-result` met", text):
        raise ValueError("route did not confirm the fight was still running after recovery")
    segments = re.split(r"kh: event damage #\d+ present=(\d+)", text)
    states = []
    for present, segment in zip(segments[1::2], segments[2::2]):
        hit = re.search(r"arena damage target=1 amount=(\d+) remaining=(\d+)", segment)
        if not hit:
            raise ValueError("damage event has no opponent HP reading")
        states.append((int(present), *map(int, hit.groups())))
    if [(d, hp) for _, d, hp in states] != [(4, 356), (5, 351), (7, 344)]:
        raise ValueError(f"unexpected Riku combo contacts: {states}")
    restore = re.search(r"combo dummy recovered hp=360 hits=3 damage=16 frame=(\d+)", text)
    if not restore:
        raise ValueError("dummy never recovered to 360 HP")
    images = sorted((int(p.stem.split("-")[-1]), p) for p in frames.glob("frame-*.ppm"))
    events = [(states[0][0] - 6, 360), *((p, hp) for p, _, hp in states), (int(restore[1]), 360)]
    track = None
    for i, (present, hp) in enumerate(events):
        end = events[i + 1][0] if i + 1 < len(events) else present + 6
        sample = next(((n, p) for n, p in images if present + 2 <= n < end), None)
        if sample is None:
            raise ValueError(f"no rendered frame after present {present} and before {end}")
        n, path = sample
        foe, player = bar_widths(path)
        if track is None:
            track = player
        expected = (hp - 240) * track // 120
        if track < 16 or player != track or foe != expected:
            raise ValueError(f"present {n}: expected foe/player {expected}/{track}px, got {foe}/{player}px")
        print(f"present {n}: foe {hp}/360 ({foe}px), player 360/360 ({player}px)")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("frames", type=Path)
    args = parser.parse_args()
    check(args.log, args.frames)
