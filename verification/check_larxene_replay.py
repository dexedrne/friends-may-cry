"""Check the native combat log from larxene-combo-dummy.route."""
import re
import sys
from pathlib import Path


def check(log):
    def events(pattern):
        return re.findall(pattern, log, re.MULTILINE)

    def require(ok, message):
        if not ok:
            raise ValueError(message)

    require(events(r"^roster hit fighter=B_EX400 side=0 bank=(\d+) KH2-atkp=(\d+)") ==
            [('0', '1847'), ('1', '1848'), ('2', '1920')], "Larxene's three attacks did not all connect")
    require(events(r"^arena damage target=1 amount=(\d+) remaining=(\d+)") ==
            [('4', '356'), ('4', '352'), ('4', '348')], "opponent HP did not match all three hits")
    require("combo dummy ended hits=3 damage=12 " in log, "dummy did not count one three-hit combo")
    finish = events(r"^roster motion bank=2 frame=(\d+) slot=1026")
    guards = events(r"^arena guard side=0 frame=(\d+)")
    poses = events(r"^roster motion bank=6 frame=(\d+) slot=1030")
    require(len(finish) == len(guards) == 1 and guards == poses, "expected one Guard and its matching motion")
    require(int(guards[0]) - int(finish[0]) == 10, "Guard missed the first recovery frame")
    reversal = events(r"^arena reversal side=0 frame=(\d+)")
    dash = events(r"^arena light dash side=0 frame=(\d+)")
    require(len(reversal) == len(dash) == 1 and int(guards[0]) < int(reversal[0]) < int(dash[0]),
            "expected Reversal followed by Light Dash after Guard")


if __name__ == "__main__":
    check(Path(sys.argv[1]).read_text())
    print("Larxene combo, HP, Guard recovery, Reversal and Light Dash passed.")
