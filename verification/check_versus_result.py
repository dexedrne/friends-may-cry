"""Check a single native Versus replay without healing."""
from pathlib import Path
import argparse
import re


def verify(host, guest, require_exchange=False, round_seconds=120, hp_preset=360, critical=False):
    start = re.search(r"^arena round 1 started frame=(\d+)$", host, re.M)
    end = re.search(r"^arena round 1 finished result=(\d) hp=(\d+),(\d+) score=(\d),(\d) frame=(\d+)$", host, re.M)
    received = re.search(r"^arena guest result=(\d) round=1 hp=(\d+),(\d+) score=(\d),(\d) host_tick=\d+$", guest, re.M)
    opening_hp = hp_preset // 2 if critical else hp_preset
    if not (start and end and received and f"arena guest round ready hp={opening_hp},{opening_hp}" in guest):
        raise ValueError("missing round start, opening guest HP, or final result")
    hp = [opening_hp, opening_hp]
    for target, amount, left in re.findall(r"^arena damage target=([01]) amount=(\d+) remaining=(\d+)$",
                                           host[start.end():end.start()], re.M):
        side = int(target)
        before, remaining = hp[side], int(left)
        expected = max(0, before - int(amount))
        # Critical leaves a fighter at 1 HP on the first lethal blow. The ledger
        # records whether Once More also protected a later hit from 1 HP.
        if critical and not expected and (before > 1 or before == 1 and remaining == 1):
            expected = 1
        if expected != remaining:
            raise ValueError(f"damage disagrees with HP for side {side}")
        hp[side] = remaining
    if require_exchange and max(hp) == opening_hp:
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
    parser.add_argument("--hp-preset", type=int, choices=(40, 80, 120, 200, 240, 360), default=360,
                        help="Arena HP preset before any Critical reduction (default: 360)")
    parser.add_argument("--critical", action="store_true", help="use Critical + Once More health rules")
    args = parser.parse_args()
    verify(args.host.read_text(), args.guest.read_text(), args.require_exchange, args.round_seconds,
           args.hp_preset, args.critical)
