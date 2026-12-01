"""Check Axel’s ground contacts in the campaign or desktop Combo Dummy replay."""
import argparse
from pathlib import Path
import re

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("log", type=Path)
parser.add_argument("--campaign", action="store_true")
args = parser.parse_args()
text = args.log.read_text()
if args.campaign:
    contacts = {(int(motion), int(attack), int(push)) for motion, attack, push in re.findall(
        r"^campaign Axel hit motion=(\d+) id=(\d+) push=(-?\d+) damage=[1-9]\d* ", text, re.M
    )}
    if not {(604, 427, 0), (612, 127, 150), (620, 129, 15)} <= contacts:
        raise SystemExit(f"Missing Axel’s campaign ground contacts: {sorted(contacts)}")
    print("Campaign Axel confirmed the same opener, ground link and finisher on live enemies")
    raise SystemExit(0)
if "practice player=Axel cpu=Roxas level=4" not in text:
    raise SystemExit("Expected Axel against the Roxas combo dummy")
chain, end, recap = text.partition("combo dummy ended hits=")
moves = [int(v) for v in re.findall(r"^combo dummy move=(\d+)", chain, re.M)]
if not end or not recap.startswith("4 damage=") or moves != [604, 612, 620, 616]:
    raise SystemExit(f"Expected four contacts in the first ground string, got {moves}")
print("Axel landed his opener, link and two finishers in one ground string")
