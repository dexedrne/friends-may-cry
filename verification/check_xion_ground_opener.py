"""Check that Xion lands the same ground attacks in Arena and campaign."""
import argparse
import re
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("arena", type=Path)
parser.add_argument("campaign", type=Path)
parser.add_argument("--close-combo", type=Path)
parser.add_argument("--dash-combo", type=Path)
parser.add_argument("--campaign-chain", action="store_true", help="require all four traced contacts on one campaign enemy")
args = parser.parse_args()
if args.campaign_chain and not args.close_combo:
    parser.error("--campaign-chain requires --close-combo")

expected = [("604", "126", "125"), ("612", "128", "75"), ("612", "147", "125"), ("620", "129", "3")]

for mode, path in [("dummy", args.arena), ("campaign", args.campaign)]:
    log = path.read_text()
    contact = re.search(
        rf"^{mode} Xion hit motion=(\d+) id=(\d+) push=(-?\d+) damage=([1-9]\d*) ",
        log,
        re.M,
    )
    if not contact or contact.groups()[:3] != ("604", "126", "125"):
        raise SystemExit(f"{mode}: first contact was not Xion's ground opener with its original knockback")
    if "kh: route: all " not in log:
        raise SystemExit(f"{mode}: replay did not finish")
print("Xion's ground opener landed with the same motion, attack ID and knockback in both modes")

for spacing, path in [("close", args.close_combo), ("dash", args.dash_combo)]:
    if path is None:
        continue
    log = path.read_text()
    first_string, marker, recap = log.partition("combo dummy ended hits=")
    attacks = re.findall(r"^dummy Xion hit motion=(\d+) id=(\d+) ", first_string, re.M)
    if spacing == "dash":
        before_opener = first_string.partition("dummy Xion hit")[0]
        dashes = re.findall(r"^arena light dash side=0 frame=\d+ distance=(\d+(?:\.\d+)?)", before_opener, re.M)
        if not any(float(distance) >= 300 for distance in dashes):
            raise SystemExit("Expected a player Light Dash from at least 300 units before the opener")
    if attacks != [row[:2] for row in expected] or not marker or not recap.startswith("4 damage=24 ") or "kh: route: all " not in log:
        raise SystemExit(f"Expected Xion's four-hit, 24-damage string at {spacing} spacing, got {attacks}")
    print(f"Xion landed all four hits as one 24-damage combo at {spacing} spacing")

if args.campaign_chain:
    campaign = args.campaign.read_text()
    if not re.search(r"`@select command-id 0x321` met ", campaign):
        raise SystemExit("Campaign did not select Xion from SWITCH")
    close = args.close_combo.read_text().partition("combo dummy ended hits=")[0]
    for mode, log in [("dummy", close), ("campaign", campaign)]:
        by_target = {}
        for motion, attack, push, target in re.findall(
            rf"^{mode} Xion hit motion=(\d+) id=(\d+) push=(-?\d+) damage=[1-9]\d* target=([0-9a-f]+) frame=\d+$",
            log, re.M,
        ):
            by_target.setdefault(target, []).append((motion, attack, push))
        if expected not in by_target.values():
            raise SystemExit(f"{mode}: expected Xion's four attack rows on one target, got {by_target}")
    print("Xion's campaign and Combo Dummy ground strings matched through the finisher")
