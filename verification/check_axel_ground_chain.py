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
parser.add_argument("--after-light-dash", action="store_true", help="require Axel to dash from the approach before the first hit")
parser.add_argument("--weapon", choices=("keyblade", "chakrams"))
args = parser.parse_args()
if args.campaign_finishing_plus and not args.compare_campaign:
    parser.error("--campaign-finishing-plus requires --compare-campaign")

if args.after_light_dash and args.campaign:
    parser.error("--after-light-dash checks the Combo Dummy route")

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
if args.weapon or args.compare_campaign or args.after_light_dash:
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
moves = list(re.finditer(r"^combo dummy move=(\d+) style=\d+ frame=(\d+) air=(\d+),(\d+)", chain, re.M))
grounded = [(int(move[1]), move[3], move[4]) for move in moves]
if not end or not recap.startswith("4 damage=34 ") or grounded != [(row[0], "0", "0") for row in expected]:
    raise SystemExit("Expected a grounded four-hit string for 34 HP")

if args.after_light_dash:
    dashes = re.findall(r"^arena light dash side=0 frame=(\d+) distance=([\d.]+)$", chain, re.M)
    if len(dashes) != 1:
        raise SystemExit("Expected one player Light Dash in the first string")
    frame, distance = dashes[0]
    if int(frame) >= int(moves[0][2]) or not 180 <= float(distance) <= 240:
        raise SystemExit(f"Expected the approach dash before the opener at 180–240 units, got {dashes[0]}")

# Full logs include the applied HP ledger. Compact older traces retain the combo recap.
if "arena damage target=" in chain:
    for i, (amount, remaining) in enumerate(((5, 355), (5, 350), (12, 338), (12, 326))):
        stop = moves[i + 1].start() if i + 1 < len(moves) else len(chain)
        ledger = re.findall(r"^arena damage target=1 amount=(\d+) remaining=(\d+)$",
                            chain[moves[i].end():stop], re.M)
        if ledger != [(str(amount), str(remaining))]:
            raise SystemExit(f"Axel motion {moves[i][1]}: expected {amount} damage and {remaining} HP, got {ledger}")

# Route tracing adds raw attack rows. Match each one to the frame that scored on the dummy.
if args.compare_campaign or "dummy Axel hit motion=" in chain:
    rows = re.findall(r"^dummy Axel hit motion=(\d+) id=(\d+) push=(-?\d+) damage=[1-9]\d* "
                      r"target=([0-9a-f]+) frame=(\d+)$", chain, re.M)
    contacts = [(int(motion), int(attack), int(push), frame) for motion, attack, push, _, frame in rows]
    expected_contacts = [(*row, move[2]) for row, move in zip(expected, moves)]
    if len({row[3] for row in rows}) != 1 or contacts != expected_contacts:
        raise SystemExit(f"Unexpected Axel contacts on the dummy: {rows}")
print("Axel landed his opener, link and two finishers in one ground string for 34 HP")

if args.compare_campaign:
    campaign = args.compare_campaign.read_text()
    check_route(campaign, "campaign")
    if not re.search(r"`@select command-id 0x322` met ", campaign):
        raise SystemExit("Campaign did not select Axel from SWITCH")
    required = expected if args.campaign_finishing_plus else expected[:3]
    check_contacts(campaign, "campaign", required)
    print(f"Axel’s first {len(required)} ground attack rows matched in campaign and Combo Dummy")
