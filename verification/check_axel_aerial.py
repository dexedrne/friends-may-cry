"""Check Axel's first aerial string in the campaign or the Air Reset drill."""
import argparse
from itertools import groupby
from pathlib import Path
import re

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("mode", choices=["campaign", "dummy"])
parser.add_argument("log", type=Path)
parser.add_argument("--air-combo-plus", action="store_true")
finisher = parser.add_mutually_exclusive_group()
finisher.add_argument("--lunar-phase", action="store_true")
finisher.add_argument("--assault-slam", action="store_true",
                      help="check the campaign slam combo or the stock dummy slam drill")
args = parser.parse_args()
text = args.log.read_text()
dummy = args.mode == "dummy"
setup = "practice player=Axel cpu=Roxas level=4" if dummy else "`@select command-id 0x322` met"
start = "combo dummy air reset frame=" if dummy else "`@expect lock-on` met"
setup_log, found, fight = text.partition(start)
if not found or setup not in setup_log or not re.search(r"^kh: route: all \d+ steps done", fight, re.M):
    raise SystemExit("Missing Axel setup, fight start or route completion")

expected = [724, 728] + ([724] if args.air_combo_plus else []) + [776 if args.lunar_phase else 732]
dummy_slam = dummy and args.assault_slam
if dummy_slam:
    expected = [724, 728, 724, 776, 732]
room = "world=02 area=04" if dummy else "world=04 area=08"
samples = re.findall(rf"^kh: route probe game-frame=(\d+) {room} .* motion=(-?\d+)$", fight, re.M)
stages = [(int(motion), int(next(group)[0])) for motion, group in groupby(samples, key=lambda row: row[1])]
first = next((i for i, (motion, _) in enumerate(stages) if motion == 724), len(stages))
chain = stages[first:first + len(expected)]
if [motion for motion, _ in chain] != expected:
    raise SystemExit(f"Expected aerial motions {expected}, saw {chain}")

# A motion can start up to seven frames before its first trace sample.
end = first + len(chain)
stop = stages[end][1] if end < len(stages) else int(samples[-1][0]) + 8
hits = re.findall(rf"^{args.mode} Axel hit motion=(\d+) id=(\d+) push=(-?\d+) damage=[1-9]\d* "
                  r"target=([0-9a-f]+) frame=(\d+)$", fight, re.M)
required = [] if dummy_slam else [(0, 433, 60)]
if not dummy:
    required.append((1, 431, 10))
if args.lunar_phase:
    required.append((len(chain) - 1, 132, 8))
elif args.assault_slam:
    required.append((len(chain) - 1, 435, 500))
common = None
for stage, attack, push in required:
    motion, frame = chain[stage]
    until = chain[stage + 1][1] if stage + 1 < len(chain) else stop
    targets = {target for m, a, p, target, f in hits if frame - 7 <= int(f) < until
               and (int(m), int(a), int(p)) == (motion, attack, push)}
    common = targets if common is None else common & targets
    if not common:
        raise SystemExit(f"Missing motion {motion}, attack {attack}, push {push} on the same opponent")

if dummy:
    opener = re.split(r"^combo dummy move=", fight, maxsplit=2, flags=re.M)
    if len(opener) < 2:
        raise SystemExit("No scored move on the dummy")
    stage, attack, push = required[0]
    motion, frame = chain[stage]
    until = chain[stage + 1][1] if stage + 1 < len(chain) else stop
    air = "1,0" if dummy_slam else "1,1"
    scored = re.match(rf"{motion} style=\d+ frame=(\d+) air={air} ", opener[1])
    if not scored or not frame - 7 <= int(scored[1]) < until:
        raise SystemExit(f"Expected motion {motion} as the first scored move during its aerial stage")
    row = (str(motion), str(attack), str(push), scored[1])
    if not any((m, a, p, f) == row and t in common for m, a, p, t, f in hits):
        raise SystemExit(f"Missing attack {attack} on the scoring frame")
    hp = re.search(r"^arena damage target=1 amount=(\d+) remaining=(\d+)$", opener[1], re.M)
    if not hp or hp.groups() != ("6", "354"):
        raise SystemExit("The first scored aerial contact did not take the dummy from 360 to 354 HP")
print(f"{args.mode}: aerial motions {expected}, confirmed attack IDs {[attack for _, attack, _ in required]}")
