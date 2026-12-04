"""Verify a single guest Xion aerial against a grounded Axel in Station Plaza."""
import argparse
import re
from pathlib import Path

from check_versus_result import verify, verify_matchup

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("host", type=Path)
parser.add_argument("guest", type=Path)
args = parser.parse_args()
host, guest = args.host.read_text(), args.guest.read_text()
verify_matchup(host, guest, ("Axel", "Xion"))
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
expected = [(204, 195, 100, 6), (205, 196, 100, 5), (206, 221, 25, 12)]
if [tuple(map(int, hit[:4])) for hit in hits] != expected:
    raise SystemExit(f"Unexpected guest contact sequence {hits}")
frames = [int(tick)] + [int(hit[4]) for hit in hits]
if frames != sorted(set(frames)):
    raise SystemExit("The contacts did not follow the input in order.")
mirrored = re.findall(r"^arena guest air motion=(20[456]) frame=\d+$", guest, re.M)
if mirrored != ["204", "205", "206"]:
    raise SystemExit(f"Unexpected guest aerial motions {mirrored}")
if not re.search(r"^arena guest result=3 round=1 hp=337,360 score=0,1 ", guest, re.M):
    raise SystemExit("Expected Axel to lose 23 HP to Xion's single attack.")
print("One guest Attack after Jump landed 6, 5 and 12 HP. Both clients finished at 337–360.")
