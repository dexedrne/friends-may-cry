"""Check Roxas's ground contacts on one story enemy and the first Combo Dummy attempt."""
import argparse
import re
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("campaign", type=Path)
parser.add_argument("dummy", type=Path)
parser.add_argument("--without-finishing-plus", type=Path, help="second dummy replay with the ability unequipped")
parser.add_argument("--equipped-campaign", type=Path, help="second story replay with Finishing Plus equipped")
args = parser.parse_args()

shared = [(604, 126, 100), (612, 127, 150), (620, 129, 15)]
finisher = (616, 129, 15)


def replay(path):
    text = path.read_text()
    if not re.search(r"^kh: route: all \d+ steps done", text, re.M):
        raise SystemExit(f"{path}: replay did not finish")
    return text


def contacts(text, mode):
    pattern = rf"^{mode} Roxas hit motion=(\d+) id=(\d+) push=(-?\d+) damage=[1-9]\d* target=([0-9a-f]+) frame=(\d+)$"
    by_target = {}
    for motion, attack, push, target, frame in re.findall(pattern, text, re.M):
        by_target.setdefault(target, []).append(((int(motion), int(attack), int(push)), int(frame)))
    return by_target


def check_dummy(path, expected, damage):
    text = replay(path)
    first, marker, rest = text.partition("combo dummy ended hits=")
    recap = f"{len(expected)} damage={damage} "
    if "practice player=Roxas cpu=Roxas level=4" not in first or not marker or not rest.startswith(recap):
        raise SystemExit(f"{path}: expected a single {len(expected)}-hit, {damage}-damage attempt")
    targets = contacts(first, "dummy")
    if len(targets) != 1 or [row for row, _ in next(iter(targets.values()))] != expected:
        raise SystemExit(f"{path}: unexpected contact rows {targets}")
    if finisher not in expected and any(row == finisher for hits in contacts(rest, "dummy").values() for row, _ in hits):
        raise SystemExit(f"{path}: the extra finisher landed after the dummy recovered")


def check_story(path, expected):
    before, locked, fight = replay(path).partition("`@expect lock-on` met at game frame ")
    if not locked or not re.search(r"`@warp hb 8 [^`]*` met at game frame ", before):
        raise SystemExit(f"{path}: missing the locked Hollow Bastion fight")
    targets = contacts(fight, "campaign")
    first = min((hits[0][1] for hits in targets.values()), default=0)
    if finisher not in expected and any(row == finisher and frame <= first + 100
                                        for hits in targets.values() for row, frame in hits):
        raise SystemExit(f"{path}: unexpected second finisher in the opening string")
    for hits in targets.values():
        opening = [row for row, frame in hits if frame <= first + 100]
        if opening == expected:
            return
    raise SystemExit(f"{path}: missing Roxas's opening string on one enemy")


check_story(args.campaign, shared)
check_dummy(args.dummy, shared + [finisher], 35)
print("Campaign and Combo Dummy matched Roxas's opener, link and first finisher. The dummy took four hits for 35 HP.")
if args.without_finishing_plus:
    check_dummy(args.without_finishing_plus, shared, 23)
    print("Unequipping Finishing Plus left three hits for 23 HP in the same drill.")
if args.equipped_campaign:
    check_story(args.equipped_campaign, shared + [finisher])
    print("Roxas landed both finishers on one story enemy with Finishing Plus equipped.")
