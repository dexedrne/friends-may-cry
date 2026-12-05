"""Verify that a Kairi Gauntlet round against Axel uses her Friends attack rows when she walks in from its first frame."""
import argparse
from pathlib import Path
import re

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("log", type=Path, help="native replay log of verification/kairi-gauntlet-walk-in.route")
parser.add_argument("--attempt", type=int, default=1,
                    help="which level-one Axel fight to check; 2 is the retried fight in gauntlet-retry-to-larxene.route")
args = parser.parse_args()
text = args.log.read_text()


def fail(message):
    raise SystemExit(f"{args.log}: {message}")


attempts = text.split("level-one gauntlet 1/3 cpu=Axel (Boss) level=1 exp=0 hp=20,24\n")
if args.attempt < 1 or len(attempts) <= args.attempt or "route: all " not in text:
    fail(f"missing level-one Axel fight {args.attempt} as a fresh run, or the route did not finish")
rest = attempts[args.attempt]
start = re.match(r"arena round 1 started frame=(\d+)\n", rest)
if not start:
    fail(f"Axel fight {args.attempt} has no round start")
round_start = int(start[1])
walks = re.findall(r"^kh: route: step \d+/\d+ line \d+ `@goto object B_EX110 radius \d+ until arena-result[^`]*` "
                   r"met at game frame (\d+) \(present \d+, after (\d+) game frames\)$", text, re.M)
walk = next((int(met) - int(after) for met, after in walks if int(met) - int(after) <= round_start <= int(met)), None)
if walk is None:
    fail(f"Kairi was not walking to Axel on the round's first frame {round_start}")
fight = rest.partition("arena round 1 finished ")[0]

hits = re.findall(r"^gauntlet Kairi hit motion=(\d+) id=(\d+) push=(-?\d+) damage=[1-9]\d* target=[0-9a-f]+ frame=(\d+)$",
                  fight, re.M)
if not hits:
    fail("no Kairi contact in the round")
finisher = next((hit for hit in hits if hit[:2] == ("620", "129")), None)
if not finisher:
    fail(f"the round has no 620/129 finisher: {[hit[:3] for hit in hits]}")
if finisher[2] != "3":
    fail(f"620/129 pushed {finisher[2]} at frame {finisher[3]} instead of Kairi's private 3 "
         f"(first contact {'/'.join(hits[0][:2])} push {hits[0][2]})")

rows = re.findall(r"^gauntlet Kairi attack row id=(\d+) table=(\w+) react=(\d+) push=(-?\d+) frame=(\d+)$", fight, re.M)
if [(row[0], row[3], row[4]) for row in rows] != [(hit[1], hit[2], hit[3]) for hit in hits]:
    fail("each Kairi contact needs its attack row line")
if rows[0][1] not in ("private", "opener"):
    fail(f"the first Kairi contact {rows[0][0]} used the {rows[0][1]} table")
shared = [row for row in rows if row[1] not in ("private", "opener")]
if shared:
    fail(f"Kairi contacts from other tables in the round: {shared}")
if not any(row[:4] == ("129", "private", "7", "3") and row[4] == finisher[3] for row in rows):
    fail("620/129 did not use the private row with reaction 7 and push 3")
print(f"gauntlet: Kairi walked in from frame {walk} into Axel fight {args.attempt} (round start {round_start}); "
      f"all {len(hits)} contacts used her Friends rows, starting with {'/'.join(hits[0][:2])}; "
      f"620/129 used push 3 and reaction 7")
