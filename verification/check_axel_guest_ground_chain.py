"""Check the host's damage and the guest's displayed motion for an Axel ground string."""
from pathlib import Path
import argparse
import re

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("host_log", type=Path)
parser.add_argument("guest_log", type=Path)
args = parser.parse_args()

host = args.host_log.read_text()
guest = args.guest_log.read_text()
mirrored = [
    tuple(map(int, event)) for event in re.findall(
        r"^arena motion mirrored side=1 motion=(20[1-3]) host_tick=(\d+)", guest, re.M
    )
]
for action in re.split(r"^duel requested atk_combo_g tick=", host, flags=re.M)[1:]:
    start = int(action.split(maxsplit=1)[0])
    hits = [
        tuple(map(int, event)) for event in re.findall(
            r"^arena strike side=1 motion=(20[1-3]) frame=(\d+)\n"
            r"arena damage target=0 amount=([1-9]\d*) remaining=(\d+)", action, re.M
        )
    ]
    if [move for move, _, _, _ in hits] != [201, 202, 203]:
        continue
    if all(any(move == shown and start <= tick <= hit for shown, tick in mirrored)
           for move, hit, _, _ in hits):
        print(f"Axel guest landed 201, 202 and 203 for {sum(hit[2] for hit in hits)} damage")
        break
else:
    raise SystemExit("No single guest attack request landed and displayed the full ground chain")
