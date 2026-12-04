"""Check an experimental two-contact Xion link in a native Versus replay."""
import argparse
from pathlib import Path
import re


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("host_log", type=Path)
parser.add_argument("guest_log", type=Path)
parser.add_argument("--player-link-values", action="store_true",
                    help="require both middle hits to match the player's knockback and HP loss")
args = parser.parse_args()
host = args.host_log.read_text()
guest = args.guest_log.read_text()

matchup = r"^arena matchup role={} host=(.+) \| guest=Xion$"
hosts = re.findall(matchup.format("host"), host, re.M)
if len(hosts) != 1 or re.findall(matchup.format("guest"), guest, re.M) != hosts:
    raise SystemExit("Expected both seats to log the same match with Xion as guest")

expected = [(201, 158), (202, 128), (202, 147), (203, 194)]
mirrored = [tuple(map(int, event)) for event in re.findall(
    r"^arena motion mirrored side=1 motion=(20[1-3]) host_tick=(\d+)", guest, re.M,
)]
verified = 0
for action in re.split(r"^duel requested atk_combo_g tick=", host, flags=re.M)[1:]:
    start = int(action.split(maxsplit=1)[0])
    hits = [tuple(map(int, event)) for event in re.findall(
        r"^arena hit side=1 motion=(\d+) attack=(\d+) push=(-?\d+) hp_loss=([1-9]\d*) frame=(\d+)$",
        action, re.M,
    )]
    if [hit[:2] for hit in hits] != expected:
        continue
    if args.player_link_values and [hit[2:4] for hit in hits[1:3]] != [(75, 4), (125, 2)]:
        continue
    opener, link, followup, finisher = [hit[4] for hit in hits]
    if not start <= opener < link < followup < finisher:
        continue
    shown = [event for event in mirrored if start <= event[1] <= finisher]
    if [motion for motion, _ in shown] != [201, 202, 203]:
        continue
    first, middle, last = [tick for _, tick in shown]
    if start <= first <= opener < middle <= link < followup < last <= finisher:
        verified += 1
        print(f"Xion guest landed and mirrored all four contacts for {sum(hit[3] for hit in hits)} HP")

if not verified:
    raise SystemExit("No single guest attack request landed and mirrored Xion’s four-contact ground string")
