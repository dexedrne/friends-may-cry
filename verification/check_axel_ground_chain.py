"""Check Axel’s ground contacts in the campaign or desktop Combo Dummy replay."""
import argparse
from pathlib import Path
import re

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("log", type=Path)
campaign_mode = parser.add_mutually_exclusive_group()
campaign_mode.add_argument("--campaign", action="store_true", help="check campaign ground contacts anywhere in the log")
campaign_mode.add_argument("--compare-campaign", type=Path, help="compare the Combo Dummy string with one campaign target")
parser.add_argument("--campaign-finishing-plus", action="store_true", help="also require the second campaign finisher")
parser.add_argument("--weapon", choices=("keyblade", "chakrams"))
args = parser.parse_args()
if args.campaign_finishing_plus and not args.compare_campaign:
    parser.error("--campaign-finishing-plus requires --compare-campaign")

expected = [(604, 427, 0), (612, 127, 150), (620, 129, 15), (616, 129, 15)]


def check_route(log, mode):
    if not re.search(r"^kh: route: all \d+ steps done", log, re.M):
        raise SystemExit(f"{mode}: Axel replay did not complete")
    if args.weapon:
        loaded_chakrams = bool(re.search(r"^kh: warn: axel-weapon-bar: W_EX010\w* chakram model [0-9a-f]+$", log, re.M))
        if loaded_chakrams != (args.weapon == "chakrams"):
            raise SystemExit(f"{mode}: expected Axel’s {args.weapon} model during the replay")


def check_contacts(log, mode, required):
    by_target = {}
    for motion, attack, push, target in re.findall(
        rf"^{mode} Axel hit motion=(\d+) id=(\d+) push=(-?\d+) damage=[1-9]\d* target=([0-9a-f]+) frame=\d+$",
        log, re.M,
    ):
        by_target.setdefault(target, []).append((int(motion), int(attack), int(push)))
    if required not in by_target.values():
        raise SystemExit(f"{mode}: expected Axel’s ordered attack rows {required} on one target, got {by_target}")


text = args.log.read_text()
if args.weapon or args.compare_campaign:
    check_route(text, "campaign" if args.campaign else "dummy")
if args.campaign:
    contacts = {(int(motion), int(attack), int(push)) for motion, attack, push in re.findall(
        r"^campaign Axel hit motion=(\d+) id=(\d+) push=(-?\d+) damage=[1-9]\d* ", text, re.M
    )}
    if not set(expected[:3]) <= contacts:
        raise SystemExit(f"Missing Axel’s campaign ground contacts: {sorted(contacts)}")
    print("Axel’s opener, link and first finisher each dealt campaign damage")
    raise SystemExit(0)
if "practice player=Axel cpu=Roxas level=4" not in text:
    raise SystemExit("Expected Axel against the Roxas combo dummy")
chain, end, recap = text.partition("combo dummy ended hits=")
moves = [int(v) for v in re.findall(r"^combo dummy move=(\d+)", chain, re.M)]
if not end or not recap.startswith("4 damage=") or moves != [row[0] for row in expected]:
    raise SystemExit(f"Expected four contacts in the first ground string, got {moves}")
print("Axel landed his opener, link and two finishers in one ground string")

if args.compare_campaign:
    campaign = args.compare_campaign.read_text()
    check_route(campaign, "campaign")
    if not re.search(r"`@select command-id 0x322` met ", campaign):
        raise SystemExit("Campaign did not select Axel from SWITCH")
    required = expected if args.campaign_finishing_plus else expected[:3]
    check_contacts(chain, "dummy", expected)
    check_contacts(campaign, "campaign", required)
    print(f"Axel’s first {len(required)} ground attack rows matched in campaign and Combo Dummy")
