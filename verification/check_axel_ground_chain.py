"""Check that Axel's first ground string lands in the desktop Combo Dummy replay."""
import argparse
from pathlib import Path
import re

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("log", type=Path)
args = parser.parse_args()
text = args.log.read_text()
if "practice player=Axel cpu=Roxas level=4" not in text:
    raise SystemExit("Expected Axel against the Roxas combo dummy")
chain, end, recap = text.partition("combo dummy ended hits=")
moves = [int(v) for v in re.findall(r"^combo dummy move=(\d+)", chain, re.M)]
if not end or not recap.startswith("4 damage=") or moves != [604, 612, 620, 616]:
    raise SystemExit(f"Expected four contacts in the first ground string, got {moves}")
print("Axel landed his opener, link and two finishers in one ground string")
