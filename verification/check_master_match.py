"""Check the HP ledger and result of the single-round Master CPU replay."""
import argparse
from pathlib import Path
import re


def check(log):
    match = re.search(r"^Master CPU match Roxas vs Axel hp=(\d+),(\d+)$", log, re.M)
    if not match or match.groups() != ("360", "360"):
        raise ValueError("expected the 360 HP Roxas vs Axel Master match")
    hp = [360, 360]
    hits = [0, 0]
    start = re.search(r"^arena round 1 started frame=(\d+)$", log[match.end():], re.M)
    if not start:
        raise ValueError("missing round start")
    combat = log[match.end() + start.end():]
    finish = re.search(r"^arena round 1 finished result=(\d+) hp=(\d+),(\d+) score=(\d+),(\d+) frame=(\d+)$", combat, re.M)
    if not finish:
        raise ValueError("missing round result")
    round_log = combat[:finish.start()]
    for side in (0, 1):
        for action in ("light dash", "guard blocked", "reversal avoided hit"):
            if f"arena {action} side={side} " not in round_log:
                raise ValueError(f"missing {action} for side {side}")
    for target, amount, remaining in re.findall(r"^arena damage target=([01]) amount=(\d+) remaining=(\d+)$", round_log, re.M):
        side = int(target)
        hp[side] = max(0, hp[side] - int(amount))
        if hp[side] != int(remaining):
            raise ValueError(f"damage ledger disagrees with side {side} at {remaining} HP")
        hits[1-side] += int(amount) > 0
    result, left, right, wins_left, wins_right, end = map(int, finish.groups())
    if not all(hits) or hp != [left, right] or (wins_left, wins_right) != (left > right, right > left):
        raise ValueError("round score or final HP disagrees with landed hits")
    if result != (2 if left > right else 3 if right > left else 4):
        raise ValueError("wrong winner")
    elapsed = end - int(start[1])
    if min(hp) and not 7200 <= elapsed <= 7201:
        raise ValueError(f"round ended with both fighters alive after {elapsed} frames")
    if "route report: 19 of 19 steps done" not in combat[finish.end():]:
        raise ValueError("incomplete match replay")
    return f"Roxas {left} HP, Axel {right} HP, {elapsed} frames, landed hits {hits[0]} and {hits[1]}"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    args = parser.parse_args()
    try:
        print(check(args.log.read_text()))
    except ValueError as error:
        parser.exit(1, f"{error}\n")
