"""Compare Sora's first aerial string in two native Sora–Kairi replays."""

import argparse
import math
import re
from pathlib import Path

from check_versus_result import verify


CHAIN = (724, 728, 724, 776)
AIR_MOTIONS = set(CHAIN) | {732, 736}
FINISHER_FRAMES = 145


def opening_gap(log, first_motion, side):
    opponent = "P_EX100" if side else "MP_KAIRI_RTN"
    for frame, objects in reversed(re.findall(r"^kh: route names game-frame=(\d+): (.+)$", log, re.M)):
        if not 0 <= first_motion - int(frame) <= 64:
            continue
        sora = re.search(r"\[AR_SORA (-?\d+),(-?\d+) d\d+\]", objects)
        kairi = re.search(rf"\[{opponent} (-?\d+),(-?\d+) d\d+\]", objects)
        if sora and kairi:
            return math.dist(tuple(map(int, sora.groups())), tuple(map(int, kairi.groups())))
    raise ValueError("Missing Sora and Kairi positions immediately before the opening.")


def read_trial(host_path, guest_path, side):
    host, guest = (Path(path).read_text() for path in (host_path, guest_path))
    verify(host, guest, round_seconds=30)
    mirrored = re.findall(rf"^arena motion mirrored side={side} motion=(\d+) host_tick=(\d+) frame=\d+$",
                          guest, re.M)
    aerial = [(int(motion), int(tick)) for motion, tick in mirrored if int(motion) in AIR_MOTIONS]
    motions = tuple(motion for motion, _ in aerial[:len(CHAIN)])
    starts = [tick for _, tick in aerial[:len(CHAIN)]]
    if motions != CHAIN or starts != sorted(set(starts)):
        raise ValueError(f"Expected {CHAIN} in increasing host ticks, found {motions} at {starts}.")
    pattern = rf"^arena Sora contact side={side} motion=(\d+) id=(-?\d+) power=(-?\d+) damage=(\d+) frame=(\d+)$"
    logged_contacts = re.findall(pattern, host, re.M)
    if not logged_contacts:
        raise ValueError("Missing Sora's contact trace on the host.")
    contacts = []
    for row in logged_contacts:
        motion, attack, power, damage, frame = map(int, row)
        if motion in AIR_MOTIONS and starts[0] <= frame <= starts[-1] + FINISHER_FRAMES:
            contacts.append((motion, attack, power, damage))
    gap = opening_gap(host, starts[0], side)
    seat = "Guest" if side else "Host"
    damage = sum(contact[3] for contact in contacts)
    ticks = [start - starts[0] for start in starts]
    print(f"{seat}: opening gap {gap:.1f}, motion ticks {list(zip(CHAIN, ticks))}, "
          f"{len(contacts)} contacts for {damage} HP.")
    print(f"  Contacts (motion, attack, power, damage): {contacts}")
    return gap, contacts


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sora-host", nargs=2, metavar=("HOST_LOG", "GUEST_LOG"), required=True)
    parser.add_argument("--sora-guest", nargs=2, metavar=("HOST_LOG", "GUEST_LOG"), required=True)
    args = parser.parse_args()
    try:
        host_gap, host_contacts = read_trial(*args.sora_host, 0)
        guest_gap, guest_contacts = read_trial(*args.sora_guest, 1)
        # Rounding four coordinates per sample can account for up to 3 units between samples.
        if abs(host_gap - guest_gap) > 3:
            raise ValueError("Opening spacing differs between the two trials.")
    except (AssertionError, OSError, ValueError) as error:
        parser.exit(2, f"Incomplete comparison: {error}\n")
    if host_contacts != guest_contacts:
        print("The aerial contact sequence differs by seat.")
        return 1
    print("Both seats matched the aerial contacts and damage.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
