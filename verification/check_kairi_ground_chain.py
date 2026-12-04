"""Verify Kairi’s opener, link and finisher without a dummy refill between hits."""
import argparse
from pathlib import Path
import re

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("log", type=Path)
parser.add_argument("--campaign", type=Path, help="also check the opener in the campaign replay")
parser.add_argument("--contact-trace", action="store_true", help="require traced attack rows and completed replays")
parser.add_argument("--campaign-chain", action="store_true", help="require all three traced attacks on one campaign enemy")
args = parser.parse_args()
if args.campaign_chain and not args.campaign:
    parser.error("--campaign-chain requires --campaign")
trace = args.contact_trace or args.campaign_chain
expected = [("604", "126", "70"), ("612", "128", "75"), ("620", "129", "3")]
contact = r" Kairi hit motion=(\d+) id=(\d+) push=(-?\d+) damage=[1-9]\d* target=([0-9a-f]+) frame=\d+$"
text = args.log.read_text()
if "practice player=Kairi cpu=Roxas level=4" not in text:
    raise SystemExit("Expected Kairi against the Roxas combo dummy")
chain, marker, recap = text.partition("combo dummy ended hits=")
moves = [int(v) for v in re.findall(r"^combo dummy move=(\d+)", chain, re.M)]
if not marker or not recap.startswith("3 damage=22 ") or moves != [604, 612, 620]:
    raise SystemExit(f"Expected a single three-hit string, got {moves}")
if trace:
    rows = re.findall(r"^dummy" + contact, chain, re.M)
    if [row[:3] for row in rows] != expected or len({row[3] for row in rows}) != 1:
        raise SystemExit(f"Expected Kairi's attack rows and knockback on one dummy, got {rows}")
    if not re.search(r"^kh: route: all \d+ steps done", text, re.M):
        raise SystemExit("Combo Dummy replay did not finish")
print("Kairi’s three ground attacks dealt 22 damage before the dummy recovered")

if args.campaign:
    campaign = args.campaign.read_text()
    if not re.search(r"`@select command-id 0x323` met ", campaign):
        raise SystemExit("Campaign did not select Kairi from Axel’s SWITCH menu")
    opener = re.search(r"^campaign Kairi hit motion=(\d+) id=(\d+) push=(-?\d+) damage=[1-9]\d* ", campaign, re.M)
    if trace:
        if not opener or opener.groups() != expected[0]:
            raise SystemExit("Campaign's first Kairi contact did not match the Combo Dummy opener")
        if not re.search(r"^kh: route: all \d+ steps done", campaign, re.M):
            raise SystemExit("Campaign replay did not finish")
    elif not re.search(r"^campaign Kairi hit motion=604 id=126 push=70 damage=[1-9]\d* ", campaign, re.M):
        raise SystemExit("Campaign did not land the same tuned Kairi opener")
    print("Kairi’s campaign opener also landed with the tuned knockback")

    if args.campaign_chain:
        by_target = {}
        for motion, attack, push, target in re.findall(r"^campaign" + contact, campaign, re.M):
            by_target.setdefault(target, []).append((motion, attack, push))
        if expected not in by_target.values():
            raise SystemExit(f"Expected Kairi's three attack rows on one campaign enemy, got {by_target}")
        print("Kairi’s campaign opener, link and finisher matched on one enemy")
