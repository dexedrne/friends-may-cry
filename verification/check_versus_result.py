"""Check the health and result of a single native Versus round."""
from pathlib import Path
import argparse
import re


DEFENSE_EVENTS = {"guard": "guard blocked", "reversal": "reversal avoided hit"}


def verify(host, guest, require_exchange=False, round_seconds=120, hp_preset=360, critical=False,
           require_defense=(), require_reconnect=False):
    start = re.search(r"^arena round 1 started frame=(\d+)$", host, re.M)
    end = re.search(r"^arena round 1 finished result=(\d) hp=(\d+),(\d+) score=(\d),(\d) frame=(\d+)$", host, re.M)
    received = re.search(r"^arena guest result=(\d) round=1 hp=(\d+),(\d+) score=(\d),(\d) host_tick=\d+$", guest, re.M)
    opening_hp = hp_preset // 2 if critical else hp_preset
    if not (start and end and received and f"arena guest round ready hp={opening_hp},{opening_hp}" in guest):
        raise ValueError("missing round start, opening guest HP, or final result")
    round_log = host[start.end():end.start()]
    for requirement in require_defense:
        seat, action = requirement.split("-")
        side = {"host": 0, "guest": 1}[seat]
        if not re.search(rf"^arena {DEFENSE_EVENTS[action]} side={side} frame=\d+$", round_log, re.M):
            raise ValueError(f"expected {seat} {action} to prevent a hit during round 1")
    hp = [opening_hp, opening_hp]
    damaged = set()
    events = (r"^arena (?:damage target=(?P<damage_target>[01]) amount=(\d+) remaining=(\d+)"
              r"|item restored side=([01]) amount=(\d+) hp=(\d+)"
              r"|Cure side=([01]) restored=(\d+) hp=(\d+) frame=\d+)$")
    paused_frames = 0
    if require_reconnect:
        guest_opening = f"arena guest round ready hp={opening_hp},{opening_hp}"
        guest_round = guest[guest.index(guest_opening):received.start()]
        for seat, log in (("host", round_log), ("guest", guest_round)):
            pauses = list(re.finditer(
                rf"^arena connection paused role={seat} frame=(\d+)$\n(.*?)"
                rf"^arena connection resumed role={seat} frame=(\d+)$", log, re.M | re.S,
            ))
            if not pauses:
                raise ValueError(f"expected {seat} to pause and resume during round 1")
            if seat == "host":
                if any(re.search(events, pause[2], re.M) for pause in pauses):
                    raise ValueError("health changed while the host was paused for a reconnect")
                paused_frames = sum(int(pause[3]) - int(pause[1]) for pause in pauses)
    for event in re.finditer(events, round_log, re.M):
        side, amount, remaining = (int(value) for value in event.groups() if value is not None)
        before = hp[side]
        if event["damage_target"] is None:
            if not (before > 0 and amount > 0 and before + amount == remaining <= opening_hp):
                raise ValueError(f"healing disagrees with HP for side {side}")
            hp[side] = remaining
            continue
        if amount:
            damaged.add(side)
        expected = max(0, before - amount)
        # Critical protects lethal damage from above 1 HP, including after healing.
        # The ledger records whether Once More protected a hit from 1 HP.
        if critical and not expected and (before > 1 or before == 1 and remaining == 1):
            expected = 1
        if expected != remaining:
            raise ValueError(f"damage disagrees with HP for side {side}")
        hp[side] = remaining
    if require_exchange and damaged != {0, 1}:
        raise ValueError("expected both fighters to take damage during the same round")
    winner = 2 if hp[0] > hp[1] else 3 if hp[1] > hp[0] else 4
    expected = (winner, *hp, int(winner == 2), int(winner == 3))
    if tuple(map(int, end.groups()[:5])) != expected or tuple(map(int, received.groups())) != expected:
        raise ValueError("final HP, winner or score disagrees between seats or with recorded health changes")
    elapsed = int(end[6]) - int(start[1])
    if min(hp) and elapsed < round_seconds * 60 + paused_frames:
        raise ValueError(f"{round_seconds}-second round ended early with both fighters alive after {elapsed} frames")
    print(f"Both seats agree on HP {hp[0]}–{hp[1]} and score {expected[3]}–{expected[4]} after {elapsed} frames.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host", type=Path)
    parser.add_argument("guest", type=Path)
    parser.add_argument("--require-exchange", action="store_true", help="require landed hits from both fighters")
    parser.add_argument("--require-reconnect", action="store_true",
                        help="require both seats to pause and resume without health changes during the pause")
    parser.add_argument("--require-defense", action="append", default=[],
                        choices=[f"{seat}-{action}" for seat in ("host", "guest") for action in DEFENSE_EVENTS],
                        help="require a hit prevented by that fighter during round 1, repeatable")
    parser.add_argument("--round-seconds", type=int, choices=(30, 60, 120), default=120,
                        help="Arena round timer setting (default: 120)")
    parser.add_argument("--hp-preset", type=int, choices=(40, 80, 120, 200, 240, 360), default=360,
                        help="Arena HP preset before any Critical reduction (default: 360)")
    parser.add_argument("--critical", action="store_true", help="use Critical + Once More health rules")
    args = parser.parse_args()
    verify(args.host.read_text(), args.guest.read_text(), args.require_exchange, args.round_seconds,
           args.hp_preset, args.critical, args.require_defense, args.require_reconnect)
