"""Check that Xion lands the same ground opener in Arena and campaign."""
import argparse
import re
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("arena", type=Path)
parser.add_argument("campaign", type=Path)
args = parser.parse_args()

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
