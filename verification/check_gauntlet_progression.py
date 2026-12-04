"""Verify the full-clear, reentry and defeat/retry routes from native runtime logs."""
import argparse
from pathlib import Path
import re

FINALE_PARTNER_HP = 28


def check(log, expected, final_step, mode="level-one gauntlet"):
    text = log.read_text()
    events = []
    partner_hp = None
    checkpoint_hp = 40 if mode == "solo riku" else None
    for line in text.splitlines():
        start = re.fullmatch(
            rf"{mode} (\d+)/3 cpu=(.+) level=(\d+) exp=(\d+) hp=(\d+),(\d+)", line
        )
        finish = re.fullmatch(
            r"arena round (\d+) finished result=(\d+) hp=(\d+),(\d+) score=(\d+),(\d+) frame=\d+",
            line,
        )
        if start:
            stage, foe, level, exp, player_hp, foe_hp = start.groups()
            if (level, exp) != ("1", "0"):
                raise ValueError(f"{log}: expected level 1 and zero EXP: {line}")
            if checkpoint_hp is not None and int(player_hp) != checkpoint_hp:
                raise ValueError(f"{log}: expected Riku to enter this fight at {checkpoint_hp} HP: {line}")
            events.append((stage, foe, player_hp, foe_hp))
            partner_hp = FINALE_PARTNER_HP if mode == "level-one gauntlet" and stage == "3" else None
        elif finish:
            round_number, result, player, foe, wins, losses = map(int, finish.groups())
            if round_number != 1:
                raise ValueError(f"{log}: each challenge stage must start a fresh round: {line}")
            if result == 2 and player > 0 and foe == 0 and (wins, losses) == (1, 0):
                if partner_hp not in (None, 0):
                    raise ValueError(f"{log}: finale ended with the second boss at {partner_hp} HP")
                if checkpoint_hp is not None:
                    checkpoint_hp = min(40, player + 5)
                events.append("win")
            elif result == 3 and player == 0 and foe > 0 and (wins, losses) == (0, 1):
                events.append("loss")
            else:
                raise ValueError(f"{log}: result disagrees with HP or score: {line}")
            partner_hp = None
        elif line.startswith("arena damage target=2 "):
            hit = re.fullmatch(r"arena damage target=2 amount=(\d+) remaining=(\d+)", line)
            if not hit or not partner_hp:
                raise ValueError(f"{log}: unexpected second-boss damage: {line}")
            amount, remaining = map(int, hit.groups())
            if not amount or remaining != max(0, partner_hp - amount):
                raise ValueError(f"{log}: second-boss HP disagrees with damage: {line}")
            partner_hp = remaining
        elif re.match(r"^kh: route: step \d+/\d+ line \d+ `@wait title-screen timeout 900` met ", line):
            events.append("title")
    if events != expected:
        raise ValueError(f"{log}: expected {expected}, got {events}")
    opening_clocks = re.findall(r"^arena clock round=(\d+)/3 time=90 you=(\d+) foe=(\d+) frame=\d+$", text, re.M)
    expected_openings = [(event[0], "0", "0") for event in expected if isinstance(event, tuple)]
    if opening_clocks != expected_openings:
        raise ValueError(f"{log}: challenge stages must open with a 90-second clock and a 0–0 score")
    steps = re.findall(r"^kh: route: step (\d+)/(\d+) line \d+ `([^`]+)` met ", text, re.M)
    if not steps or steps[-1][2] != final_step:
        raise ValueError(f"{log}: missing final route assertion {final_step}")
    if any(int(step) != index or int(total) != len(steps)
           for index, (step, total, _) in enumerate(steps, 1)):
        raise ValueError(f"{log}: missing or out-of-order route steps")
    print(f"{log.name}: verified {len(events)} {mode} events and all {len(steps)} route steps")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("clear_log", type=Path)
    parser.add_argument("retry_log", type=Path)
    parser.add_argument("--solo-riku", action="store_true", help="verify the Solo Riku clear and checkpoint routes")
    args = parser.parse_args()
    if args.solo_riku:
        axel = ("1", "Axel (Boss)", "40", "24")
        larxene = ("2", "Larxene", "40", "36")
        roxas = ("3", "Roxas (Boss)", "40", "40")
        checkpoint = ("2", "Larxene", "26", "36")
        check(args.clear_log, [axel, "win", larxene, "win", roxas, "win", "title"],
              "@wait title-screen timeout 900", "solo riku")
        check(args.retry_log, [axel, "win", checkpoint, "loss", checkpoint],
              "@expect not save-exp-at-least 1", "solo riku")
    else:
        axel = ("1", "Axel (Boss)", "20", "24")
        larxene = ("2", "Larxene", "20", "36")
        marluxia = ("3", "Marluxia", "20", "36")
        check(args.clear_log, [axel, "win", larxene, "win", marluxia, "win", "title", axel, "win"],
              "@press B until arena-result every 17 hold 4 timeout 700")
        check(args.retry_log, [axel, "win", larxene, "loss", axel, "win", larxene], "@expect not hp-at-most 19")
