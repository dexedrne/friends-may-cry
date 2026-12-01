"""Verify the full-clear and defeat/retry routes from native runtime logs."""
import argparse
from pathlib import Path
import re


def check(log, expected, final_step):
    text = log.read_text()
    events = []
    for line in text.splitlines():
        start = re.fullmatch(
            r"level-one gauntlet ([123])/3 cpu=(.+) level=1 exp=0 hp=(\d+),(\d+)", line
        )
        finish = re.fullmatch(
            r"arena round 1 finished result=([23]) hp=(\d+),(\d+) score=(\d+),(\d+) frame=\d+",
            line,
        )
        if start:
            events.append(start.groups())
        elif finish:
            result, player, foe, wins, losses = map(int, finish.groups())
            if result == 2 and player > 0 and foe == 0 and (wins, losses) == (1, 0):
                events.append("win")
            elif result == 3 and player == 0 and foe > 0 and (wins, losses) == (0, 1):
                events.append("loss")
            else:
                raise ValueError(f"{log}: result disagrees with HP or score: {line}")
    if events != expected:
        raise ValueError(f"{log}: expected {expected}, got {events}")
    if not re.search(rf"^kh: route: step (\d+)/\1 line \d+ `{re.escape(final_step)}` met ", text, re.M):
        raise ValueError(f"{log}: missing final route assertion {final_step}")
    print(f"{log.name}: verified {len(events)} Gauntlet events and final route step")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("clear_log", type=Path)
    parser.add_argument("retry_log", type=Path)
    args = parser.parse_args()
    axel = ("1", "Axel (Boss)", "20", "24")
    larxene = ("2", "Larxene", "20", "36")
    marluxia = ("3", "Marluxia", "20", "36")
    check(args.clear_log, [axel, "win", larxene, "win", marluxia, "win"], "@wait title-screen timeout 900")
    check(args.retry_log, [axel, "win", larxene, "loss", axel, "win", larxene], "@expect not hp-at-most 19")
