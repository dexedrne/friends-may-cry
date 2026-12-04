"""Verify Xion's first aerial string on a campaign enemy and the Sandlot dummy."""
import argparse
from collections import defaultdict
from itertools import groupby
from pathlib import Path
import re


def fight_log(path, setup, start):
    before, found, fight = path.read_text().partition(start)
    if not found or setup not in before or not re.search(r"^kh: route: all \d+ steps done", fight, re.M):
        raise SystemExit(f"{path}: missing fighter setup, start of drill or route completion")
    return fight


def check_string(path, mode, base):
    dummy = mode == "dummy"
    setup = "practice player=Xion cpu=Roxas level=4" if dummy else "`@select command-id 0x321` met"
    start = "combo dummy air reset frame=" if dummy else "`@expect lock-on` met"
    fight = fight_log(path, setup, start)
    rows = [(724, 131, 125), (728, 132, 125)]
    rows += [(732, 133, 3)] if base else [(724, 131, 125), (776, 915, 10)]
    room = "02 area=04" if dummy else "04 area=08"
    probes = re.findall(rf"^kh: route probe game-frame=(\d+) world={room} .* motion=(-?\d+)$", fight, re.M)
    stages = [(int(m), int(next(group)[0])) for m, group in groupby(probes, key=lambda row: row[1])]
    first = next((i for i, (m, _) in enumerate(stages) if m == 724), len(stages))
    chain = stages[first:first + len(rows)]
    if [m for m, _ in chain] != [m for m, _, _ in rows]:
        raise SystemExit(f"{path}: unexpected first aerial motions {chain}")
    end = first + len(chain)
    stop = stages[end][1] if end < len(stages) else int(probes[-1][0]) + 8
    hits = re.findall(rf"^{mode} Xion hit motion=(\d+) id=(\d+) push=(-?\d+) damage=[1-9]\d* "
                      r"target=([0-9a-f]+) frame=(\d+)$", fight, re.M)
    targets = defaultdict(list)
    for motion, attack, push, target, frame in hits:
        if chain[0][1] - 7 <= int(frame) < stop:
            targets[target].append((int(motion), int(attack), int(push), int(frame)))
    for contacts in targets.values():
        if [hit[:3] for hit in contacts] == rows:
            break
    else:
        raise SystemExit(f"{path}: first aerial string did not land in order on one opponent")
    if dummy:
        ledger = [line for line in fight.splitlines()
                  if line.startswith(("combo dummy move=", "arena damage target=1 "))]
        hp = 360
        for i, ((motion, _, _, frame), damage) in enumerate(zip(contacts, [6, 6, 12] if base else [6, 6, 6, 3])):
            hp -= damage
            if (len(ledger) < 2*i + 2 or
                not re.match(rf"combo dummy move={motion} style=\d+ frame={frame} air=1,[01] ", ledger[2*i]) or
                ledger[2*i + 1] != f"arena damage target=1 amount={damage} remaining={hp}"):
                raise SystemExit(f"{path}: dummy score disagrees with motion {motion} at frame {frame}")
    print(f"{mode}: confirmed aerial attack IDs {[a for _, a, _ in rows]} on one opponent")


def check_gauntlet(path):
    fight = fight_log(path, "level-one gauntlet 1/3 cpu=Axel (Boss) level=1 exp=0 hp=20,24",
                      "`@expect lock-on` met")
    battle, won, transition = fight.partition("arena round 1 finished result=2 hp=20,0 score=1,0")
    loading, next_round, _ = transition.partition("level-one gauntlet 2/3 cpu=Larxene level=1 exp=0 hp=20,36")
    if not won or not next_round:
        raise SystemExit(f"{path}: missing Axel win or Larxene starting HP")
    scores = re.findall(r"^arena damage target=1 amount=(\d+) remaining=(\d+)$", battle, re.M)
    if scores != [("4", str(hp)) for hp in (20, 16, 12, 8, 4, 0)]:
        raise SystemExit(f"{path}: unexpected Axel damage ledger")
    events = "\n".join(line for line in battle.splitlines() if line.startswith(("gauntlet Xion hit ", "arena damage ")))
    ko = re.search(r"^gauntlet Xion hit motion=776 id=915 push=10 damage=[1-9]\d* target=([0-9a-f]+) frame=\d+\n"
                   r"arena damage target=1 amount=4 remaining=0$", events, re.M)
    _, confirmed, after_wait = loading.partition("`@wait frames 30` met")
    if not ko or not confirmed or not re.search(rf"^gauntlet Xion hit motion=776 id=917 push=12 damage=[1-9]\d* "
                                                 rf"target={ko[1]} frame=\d+$", after_wait, re.M):
        raise SystemExit(f"{path}: missing finisher or its late contact on the same boss")
    if re.search(r"^arena damage target=", loading, re.M):
        raise SystemExit(f"{path}: damage scored between the result and Larxene's start")
    print("gauntlet: Xion defeated Axel and his final HP stayed frozen through the late finisher contact")


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("campaign", type=Path)
parser.add_argument("dummy", type=Path)
parser.add_argument("--base-dummy", type=Path, help="Air Combo Plus and Lunar Phase unequipped")
parser.add_argument("--gauntlet", type=Path, help="check Xion finishing Axel and advancing to Larxene")
args = parser.parse_args()
check_string(args.campaign, "campaign", True)
check_string(args.dummy, "dummy", False)
if args.base_dummy:
    check_string(args.base_dummy, "dummy", True)
if args.gauntlet:
    check_gauntlet(args.gauntlet)
