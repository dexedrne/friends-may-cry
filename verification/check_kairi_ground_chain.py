"""Verify Kairi’s opener, link and finisher without a dummy refill between hits."""
import argparse
from pathlib import Path
import re

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("log", type=Path)
parser.add_argument("--campaign", type=Path, help="also check the opener in the campaign replay")
args = parser.parse_args()
text = args.log.read_text()
if "practice player=Kairi cpu=Roxas level=4" not in text:
    raise SystemExit("Expected Kairi against the Roxas combo dummy")
chain, marker, recap = text.partition("combo dummy ended hits=")
moves = [int(v) for v in re.findall(r"^combo dummy move=(\d+)", chain, re.M)]
if not marker or not recap.startswith("3 damage=22 ") or moves != [604, 612, 620]:
    raise SystemExit(f"Expected a single three-hit string, got {moves}")
print("Kairi’s three ground attacks dealt 22 damage before the dummy recovered")

if args.campaign:
    campaign = args.campaign.read_text()
    if not re.search(r"`@select command-id 0x323` met ", campaign):
        raise SystemExit("Campaign did not select Kairi from Axel’s SWITCH menu")
    if not re.search(r"^campaign Kairi hit motion=604 id=126 push=70 damage=[1-9]\d* ", campaign, re.M):
        raise SystemExit("Campaign did not land the same tuned Kairi opener")
    print("Kairi’s campaign opener also landed with the tuned knockback")
