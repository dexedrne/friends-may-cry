"""Check that Xion lands the same ground opener in Arena and campaign."""
import argparse
import re
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("arena", type=Path)
parser.add_argument("campaign", type=Path)
parser.add_argument("--close-combo", type=Path)
parser.add_argument("--dash-combo", type=Path)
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

for spacing, path in [("close", args.close_combo), ("dash", args.dash_combo)]:
    if path is None:
        continue
    log = path.read_text()
    first_string, marker, recap = log.partition("combo dummy ended hits=")
    attacks = re.findall(r"^dummy Xion hit motion=(\d+) id=(\d+) ", first_string, re.M)
    expected = [("604", "126"), ("612", "128"), ("612", "147"), ("620", "129")]
    if spacing == "dash":
        before_opener = first_string.partition("dummy Xion hit")[0]
        dashes = re.findall(r"^arena light dash side=0 frame=\d+ distance=(\d+(?:\.\d+)?)", before_opener, re.M)
        if not any(float(distance) >= 300 for distance in dashes):
            raise SystemExit("Expected a player Light Dash from at least 300 units before the opener")
    if attacks != expected or not marker or not recap.startswith("4 damage=24 ") or "kh: route: all " not in log:
        raise SystemExit(f"Expected Xion's four-hit, 24-damage string at {spacing} spacing, got {attacks}")
    print(f"Xion landed all four hits as one 24-damage combo at {spacing} spacing")
