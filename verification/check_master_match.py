"""Check the HP ledger and result of the single-round Master CPU replay."""
import argparse
from pathlib import Path
import re


def check(log, swapped=False, axel_mirror=False):
    fighters = ("Axel", "Roxas") if swapped else ("Roxas", "Axel")
    if axel_mirror:
        fighters = ("Axel", "Axel")
    match = re.search(rf"^Master CPU match {fighters[0]} vs {fighters[1]} hp=(\d+),(\d+)$", log, re.M)
    if not match or match.groups() != ("360", "360"):
        raise ValueError(f"expected the 360 HP {fighters[0]} vs {fighters[1]} Master match")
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
    actions = ("light dash", "guard blocked", "reversal avoided hit")
    if axel_mirror:
        actions = ("light dash", "guard", "reversal")
    for side in (0, 1):
        for action in actions:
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
    steps = 29 if axel_mirror else 31 if swapped else 25
    if f"route report: {steps} of {steps} steps done" not in combat[finish.end():]:
        raise ValueError("incomplete match replay")
    counter_summary = []
    for side, fighter in enumerate(fighters):
        attempts = {int(opened): int(frame) for opened, frame in re.findall(
            rf"arena CPU counter try side={side} opened=(\d+) frame=(\d+)", round_log)}
        credited = re.findall(rf"arena CPU counter landed side={side} kind=\d+ damage=\d+ frame=(\d+) delay=(\d+)", round_log)
        # An attack already in flight can score during a new defensive opening.
        matched = sum(int(frame) - int(delay) in attempts and attempts[int(frame) - int(delay)] <= int(frame)
                      for frame, delay in credited)
        counter_summary.append(f"{fighter} {matched}/{len(attempts)} openings with a counter attempt and damage")
    return ", ".join(counter_summary) + "\n" + f"{fighters[0]} {left} HP, {fighters[1]} {right} HP, {elapsed} frames, landed hits {hits[0]} and {hits[1]}"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    matchup = parser.add_mutually_exclusive_group()
    matchup.add_argument("--axel-mirror", action="store_true", help="expect Axel in both slots")
    matchup.add_argument("--swapped", action="store_true", help="expect Axel in the first slot and Roxas in the second")
    args = parser.parse_args()
    try:
        print(check(args.log.read_text(), args.swapped, args.axel_mirror))
    except ValueError as error:
        parser.exit(1, f"{error}\n")
