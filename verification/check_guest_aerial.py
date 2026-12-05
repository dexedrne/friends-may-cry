"""Verify a single guest aerial from a manual Jump against a grounded host in Station Plaza."""
import argparse
import re
from pathlib import Path

from check_versus_result import verify, verify_matchup

# Guest: (host, companion contacts as motion, attack, push, HP loss, final host HP).
# Roxas's companion rig shares Xion's aerial bank.
GUESTS = {
    "Xion": ("Axel", [(204, 195, 100, 6), (205, 196, 100, 5), (206, 221, 25, 12)], 337),
    "Roxas": ("Axel", [(204, 195, 100, 6), (205, 196, 100, 5), (206, 221, 25, 12)], 337),
    "Axel": ("Xion", [(204, 433, 60, 6), (205, 431, 10, 6)], 348),
}

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("host", type=Path)
parser.add_argument("guest", type=Path)
parser.add_argument("--guest", dest="fighter", choices=GUESTS, default="Xion")
args = parser.parse_args()
opponent, expected, final_hp = GUESTS[args.fighter]
host, guest = args.host.read_text(), args.guest.read_text()
verify_matchup(host, guest, (opponent, args.fighter))
verify(host, guest, round_seconds=30)
if not all(re.search(r"^kh: route: all \d+ steps done", log, re.M) for log in (host, guest)):
    raise SystemExit("Both input routes must finish.")

requests = re.findall(r"^duel requested (\w+) tick=(\d+) .* prior_motion=(\d+)$", host, re.M)
jumps = re.findall(r"^arena guest jump frame=(\d+)$", host, re.M)
if len(requests) != 1 or len(jumps) != 1:
    raise SystemExit("Expected one guest Jump and one attack request.")
action, tick, motion = requests[0]
if action != "atk_combo_a" or motion not in ("3", "4") or int(tick) <= int(jumps[0]):
    raise SystemExit("The attack did not start from the manual Jump.")

hits = re.findall(r"^arena hit side=1 motion=(\d+) attack=(\d+) push=(-?\d+) hp_loss=(\d+) frame=(\d+)$", host, re.M)
if [tuple(map(int, hit[:4])) for hit in hits] != expected:
    raise SystemExit(f"Unexpected guest contact sequence {hits}")
frames = [int(hit[4]) for hit in hits]
if frames[0] < int(tick) or frames != sorted(set(frames)):
    raise SystemExit("The contacts did not follow the input in order.")
# Without the Jump handoff the guest landed first and the aerial connected 114 frames after the tap.
if frames[0] - int(tick) > 40:
    raise SystemExit(f"The first contact came {frames[0] - int(tick)} frames after the tap; expected 40 or fewer.")
mirrored = re.findall(r"^arena guest air motion=(20[456]) frame=\d+$", guest, re.M)
if mirrored != ["204", "205", "206"]:
    raise SystemExit(f"Unexpected guest aerial motions {mirrored}")
if not re.search(rf"^arena guest result=3 round=1 hp={final_hp},360 score=0,1 ", guest, re.M):
    raise SystemExit(f"Expected {opponent} to finish at {final_hp} HP after {args.fighter}'s single attack.")
landed = ", ".join(str(row[3]) for row in expected)
print(f"One guest {args.fighter} Attack after Jump landed {landed} HP, the first {frames[0] - int(tick)} frames "
      f"after the tap. Both clients finished at {final_hp}–360.")
