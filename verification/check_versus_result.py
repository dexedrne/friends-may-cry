"""Check a single 360-HP native Versus replay without healing."""
from pathlib import Path
import argparse
import re


def verify(host, guest, require_exchange=False, round_seconds=120):
    start = re.search(r"^arena round 1 started frame=(\d+)$", host, re.M)
    end = re.search(r"^arena round 1 finished result=(\d) hp=(\d+),(\d+) score=(\d),(\d) frame=(\d+)$", host, re.M)
    received = re.search(r"^arena guest result=(\d) round=1 hp=(\d+),(\d+) score=(\d),(\d) host_tick=\d+$", guest, re.M)
    if not (start and end and received and "arena guest round ready hp=360,360" in guest):
        raise ValueError("missing round start, opening guest HP, or final result")
    hp = [360, 360]
    for target, amount, left in re.findall(r"^arena damage target=([01]) amount=(\d+) remaining=(\d+)$",
                                           host[start.end():end.start()], re.M):
        side = int(target)
        hp[side] = max(0, hp[side] - int(amount))
        if hp[side] != int(left):
            raise ValueError(f"damage disagrees with HP for side {side}")
    if require_exchange and max(hp) == 360:
        raise ValueError("expected both fighters to take damage during the same round")
    winner = 2 if hp[0] > hp[1] else 3 if hp[1] > hp[0] else 4
    expected = (winner, *hp, int(winner == 2), int(winner == 3))
    if tuple(map(int, end.groups()[:5])) != expected or tuple(map(int, received.groups())) != expected:
        raise ValueError("final HP, winner or score disagrees between seats or with recorded damage")
    elapsed = int(end[6]) - int(start[1])
    if min(hp) and elapsed < round_seconds * 60:
        raise ValueError(f"{round_seconds}-second round ended early with both fighters alive after {elapsed} frames")
    print(f"Both seats agree on HP {hp[0]}–{hp[1]} and score {expected[3]}–{expected[4]} after {elapsed} frames.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host", type=Path)
    parser.add_argument("guest", type=Path)
    parser.add_argument("--require-exchange", action="store_true", help="require landed hits from both fighters")
    parser.add_argument("--round-seconds", type=int, choices=(30, 60, 120), default=120,
                        help="Arena round timer setting (default: 120)")
    args = parser.parse_args()
    verify(args.host.read_text(), args.guest.read_text(), args.require_exchange, args.round_seconds)
