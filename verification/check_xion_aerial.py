"""Verify Xion or Kairi's first aerial string in campaign and on the Sandlot dummy."""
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


def check_string(path, mode, base, fighter, crowd=False):
    dummy = mode == "dummy"
    command = "0x323" if fighter == "Kairi" else "0x321"
    setup = f"practice player={fighter} cpu=Roxas level=4" if dummy else f"`@select command-id {command}` met"
    start = "combo dummy air reset frame=" if dummy else "`@expect lock-on` met"
    fight = fight_log(path, setup, start)
    rows = [(724, 131, 125), (728, 132, 125)]
    finisher = (736, 134, 5) if crowd else (732, 133, 3)
    rows += [finisher] if base else [(724, 131, 125), (776, 915, 10)]
    room = "02 area=04" if dummy else "04 area=08"
    probes = re.findall(rf"^kh: route probe game-frame=(\d+) world={room} .* motion=(-?\d+)$", fight, re.M)
    stages = [(int(m), int(next(group)[0])) for m, group in groupby(probes, key=lambda row: row[1])]
    first = next((i for i, (m, _) in enumerate(stages) if 724 <= m <= 776), len(stages))
    chain = stages[first:first + len(rows)]
    if [m for m, _ in chain] != [m for m, _, _ in rows]:
        raise SystemExit(f"{path}: unexpected first aerial motions {chain}")
    end = first + len(chain)
    stop = stages[end][1] if end < len(stages) else int(probes[-1][0]) + 8
    hits = re.findall(rf"^{mode} {fighter} hit motion=(\d+) id=(\d+) push=(-?\d+) damage=[1-9]\d* "
                      r"target=([0-9a-f]+) frame=(\d+)$", fight, re.M)
    targets = defaultdict(list)
    for motion, attack, push, target, frame in hits:
        if chain[0][1] - 7 <= int(frame) < stop:
            targets[target].append((int(motion), int(attack), int(push), int(frame)))
    matches = [contacts for contacts in targets.values() if [hit[:3] for hit in contacts] == rows]
    if len(matches) < (2 if crowd else 1):
        raise SystemExit(f"{path}: opponents taking the complete first aerial string: {len(matches)}")
    if dummy:
        ledger = [line for line in fight.splitlines()
                  if line.startswith(("combo dummy move=", "arena damage target=1 "))]
        hp = 360
        for i, ((motion, _, _, frame), damage) in enumerate(zip(matches[0], [6, 6, 12] if base else [6, 6, 6, 3])):
            hp -= damage
            if (len(ledger) < 2*i + 2 or
                not re.match(rf"combo dummy move={motion} style=\d+ frame={frame} air=1,[01] ", ledger[2*i]) or
                ledger[2*i + 1] != f"arena damage target=1 amount={damage} remaining={hp}"):
                raise SystemExit(f"{path}: dummy score disagrees with motion {motion} at frame {frame}")
    print(f"{mode}: confirmed aerial attack IDs {[a for _, a, _ in rows]} (distinct targets: {len(matches)})")


def check_gauntlet(path, fighter):
    fight = fight_log(path, "level-one gauntlet 1/3 cpu=Axel (Boss) level=1 exp=0 hp=20,24",
                      "`@expect lock-on` met")
    battle, won, transition = fight.partition("arena round 1 finished result=2 hp=20,0 score=1,0")
    loading, next_round, _ = transition.partition("level-one gauntlet 2/3 cpu=Larxene level=1 exp=0 hp=20,36")
    if not won or not next_round:
        raise SystemExit(f"{path}: missing Axel win or Larxene starting HP")
    scores = re.findall(r"^arena damage target=1 amount=(\d+) remaining=(\d+)$", battle, re.M)
    if scores != [("4", str(hp)) for hp in (20, 16, 12, 8, 4, 0)]:
        raise SystemExit(f"{path}: unexpected Axel damage ledger")
    events = "\n".join(line for line in battle.splitlines() if line.startswith((f"gauntlet {fighter} hit ", "arena damage ")))
    ko = re.search(rf"^gauntlet {fighter} hit motion=776 id=915 push=10 damage=[1-9]\d* target=([0-9a-f]+) frame=\d+\n"
                   r"arena damage target=1 amount=4 remaining=0$", events, re.M)
    _, confirmed, after_wait = loading.partition("`@wait frames 30` met")
    if not ko or not confirmed or not re.search(rf"^gauntlet {fighter} hit motion=776 id=917 push=12 damage=[1-9]\d* "
                                                 rf"target={ko[1]} frame=\d+$", after_wait, re.M):
        raise SystemExit(f"{path}: missing finisher or its late contact on the same boss")
    if re.search(r"^arena damage target=", loading, re.M):
        raise SystemExit(f"{path}: damage scored between the result and Larxene's start")
    print(f"gauntlet: {fighter} defeated Axel and his final HP stayed frozen through the late finisher contact")


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--fighter", choices=("Xion", "Kairi"), default="Xion")
parser.add_argument("campaign", type=Path)
parser.add_argument("dummy", type=Path)
parser.add_argument("--crowd-campaign", type=Path, help="check attack 134 finishing the string on two enemies")
parser.add_argument("--base-dummy", type=Path, help="Air Combo Plus and Lunar Phase unequipped")
parser.add_argument("--gauntlet", type=Path, help="check the player finishing Axel and advancing to Larxene")
args = parser.parse_args()
check_string(args.campaign, "campaign", True, args.fighter)
if args.crowd_campaign:
    check_string(args.crowd_campaign, "campaign", True, args.fighter, crowd=True)
check_string(args.dummy, "dummy", False, args.fighter)
if args.base_dummy:
    check_string(args.base_dummy, "dummy", True, args.fighter)
if args.gauntlet:
    check_gauntlet(args.gauntlet, args.fighter)
