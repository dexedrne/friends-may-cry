"""Check that Xion lands the same ground opener in Arena and campaign."""
import argparse
import re
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("arena", type=Path)
parser.add_argument("campaign", type=Path)
parser.add_argument("--close-combo", type=Path)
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

if args.close_combo:
    log = args.close_combo.read_text()
    first_string, _, _ = log.partition("combo dummy ended hits=")
    attacks = re.findall(r"^dummy Xion hit motion=(\d+) id=(\d+) ", first_string, re.M)
    expected = [("604", "126"), ("612", "128"), ("612", "147"), ("620", "129")]
    if attacks != expected or "combo dummy ended hits=4 damage=24 " not in log or "kh: route: all " not in log:
        raise SystemExit(f"Expected Xion's close-range four-hit, 24-damage string, got {attacks}")
    print("Xion landed the opener, both follow-up hits and the finisher as one 24-damage combo")
