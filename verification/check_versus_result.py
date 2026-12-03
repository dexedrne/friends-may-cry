"""Check health and results in native single-round Versus matches."""
from pathlib import Path
import argparse
import math
import re


DEFENSE_EVENTS = {"guard": "guard blocked", "reversal": "reversal avoided hit"}
HOST_START = r"^arena round 1 started frame=(\d+)$"
HOST_RESULT = r"^arena round 1 finished result=(\d) hp=(\d+),(\d+) score=(\d),(\d) frame=(\d+)$"
GUEST_START = r"^arena guest round ready hp=(\d+),(\d+)$"
GUEST_RESULT = r"^arena guest result=(\d) round=1 hp=(\d+),(\d+) score=(\d),(\d) host_tick=(\d+)$"
HOST_RESULT_PREFIX = r"^arena round \d+ finished "
GUEST_RESULT_PREFIX = r"^arena guest result="


def verify_matchup(host, guest, fighters):
    expected = tuple(fighters)
    for role, log in (("host", host), ("guest", guest)):
        announced = re.findall(rf"^arena matchup role={role} host=(.+) \| guest=(.+)$", log, re.M)
        if announced != [expected]:
            raise ValueError(f"{role} logged {announced}, expected one matchup with {expected}")


def verify_guest_stick(round_log):
    # Host traces encode the guest's world-space stick heading as 0x80 through 0x8f.
    samples = list(re.finditer(
        r"^coop sample frame=(\d+) slot=1 actor=([0-9a-f]+) input=(8[0-9a-f]) "
        r"xyz=\((-?\d+\.\d+),-?\d+\.\d+,(-?\d+\.\d+)\)$",
        round_log, re.M,
    ))
    moves = []
    for start, end in zip(samples, samples[1:]):
        if start[2] != end[2] or int(end[1]) - int(start[1]) != 30:
            continue
        heading = int(start[3], 16) - 0x80
        change = (int(end[3], 16) - int(start[3], 16) + 8) % 16 - 8
        if abs(change) > 1:
            continue  # The following camera can shift a held stick by one heading.
        yaw = (heading + change / 2) * math.tau / 16
        dx, dz = float(end[4]) - float(start[4]), float(end[5]) - float(start[5])
        forward = dx * math.sin(yaw) + dz * math.cos(yaw)
        distance = math.hypot(dx, dz)
        # Stock guests travel up to two units per frame. A teleport is not stick movement.
        if forward < 25 or distance > 65 or forward < 0.9 * distance:
            continue
        for actor, earlier, earlier_x, earlier_z, earlier_forward in moves:
            if actor != start[2] or dx * earlier_x + dz * earlier_z >= 0:
                continue
            if not re.search(r"^arena damage target=1 ", round_log[earlier:end.start()], re.M):
                return earlier_forward, forward
        moves.append((start[2], start.end(), dx, dz, forward))
    raise ValueError("expected the guest's stick to move the same fighter in opposing directions without taking a hit")


def verify(host, guest, require_exchange=False, round_seconds=120, hp_preset=360, critical=False,
           require_defense=(), require_reconnect=False, require_guest_stick=False, require_critical_heal=None):
    start = re.search(HOST_START, host, re.M)
    ready = re.search(GUEST_START, guest, re.M)
    host_count = len(re.findall(HOST_RESULT_PREFIX, host, re.M))
    guest_count = len(re.findall(GUEST_RESULT_PREFIX, guest, re.M))
    if host_count != 1 or guest_count != 1:
        raise ValueError(f"expected one final result per seat, got {host_count} host and {guest_count} guest")
    end = re.search(HOST_RESULT, host, re.M)
    received = re.search(GUEST_RESULT, guest, re.M)
    opening_hp = hp_preset // 2 if critical else hp_preset
    if not (start and end and start.end() < end.start() and ready and received and ready.end() < received.start()):
        raise ValueError("missing round start, opening guest HP, or final result")
    if tuple(map(int, ready.groups())) != (opening_hp, opening_hp):
        raise ValueError(f"expected both fighters to start with {opening_hp} HP")
    round_log = host[start.end():end.start()]
    guest_travel = verify_guest_stick(round_log) if require_guest_stick else None
    for requirement in require_defense:
        seat, action = requirement.split("-")
        side = {"host": 0, "guest": 1}[seat]
        if not re.search(rf"^arena {DEFENSE_EVENTS[action]} side={side} frame=\d+$", round_log, re.M):
            raise ValueError(f"expected {seat} {action} to prevent a hit during round 1")
    hp = [opening_hp, opening_hp]
    damaged = set()
    protected = set()
    healed_from_one = set()
    protected_after_heal = set()
    events = (r"^arena (?:damage target=(?P<damage_target>[01]) amount=(\d+) remaining=(\d+)"
              r"|item restored side=([01]) amount=(\d+) hp=(\d+)"
              r"|Cure side=([01]) restored=(\d+) hp=(\d+) frame=\d+)$")
    paused_frames = 0
    if require_reconnect:
        guest_round = guest[ready.end():received.start()]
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
            if before == 1 and side in protected:
                healed_from_one.add(side)
            hp[side] = remaining
            continue
        if amount:
            damaged.add(side)
        expected = max(0, before - amount)
        # Critical protects lethal damage from above 1 HP, including after healing.
        # The ledger records whether Once More protected a hit from 1 HP.
        if critical and not expected and (before > 1 or before == 1 and remaining == 1):
            expected = 1
            if before > 1:
                protected.add(side)
                if side in healed_from_one:
                    protected_after_heal.add(side)
        if expected != remaining:
            raise ValueError(f"damage disagrees with HP for side {side}")
        hp[side] = remaining
    if require_exchange and damaged != {0, 1}:
        raise ValueError("expected both fighters to take damage during the same round")
    if require_critical_heal is not None and {"host": 0, "guest": 1}[require_critical_heal] not in protected_after_heal:
        raise ValueError(f"expected the {require_critical_heal} to survive a lethal hit, heal from 1 HP, and survive another lethal hit")
    winner = 2 if hp[0] > hp[1] else 3 if hp[1] > hp[0] else 4
    expected = (winner, *hp, int(winner == 2), int(winner == 3))
    if tuple(map(int, end.groups()[:5])) != expected or tuple(map(int, received.groups()[:5])) != expected:
        raise ValueError("final HP, winner or score disagrees between seats or with recorded health changes")
    elapsed = int(end[6]) - int(start[1])
    if min(hp) and elapsed < round_seconds * 60 + paused_frames:
        raise ValueError(f"{round_seconds}-second round ended early with both fighters alive after {elapsed} frames")
    print(f"Both seats agree on HP {hp[0]}–{hp[1]} and score {expected[3]}–{expected[4]} after {elapsed} frames.")
    if guest_travel is not None:
        print(f"The host saw guest stick travel of {guest_travel[0]:.1f} and {guest_travel[1]:.1f} units in opposite directions.")
    if require_critical_heal is not None:
        print(f"The {require_critical_heal} survived lethal damage twice with a heal from 1 HP in between.")
    return end, int(received[6])


def match_segments(log, pattern):
    starts = [event.start() for event in re.finditer(pattern, log, re.M)]
    return [log[start:end] for start, end in zip(starts, starts[1:] + [len(log)])]


def verify_rematches(host, guest, rematches, **rules):
    host_matches = match_segments(host, HOST_START)
    guest_matches = match_segments(guest, GUEST_START)
    count = rematches + 1
    if len(host_matches) != count or len(guest_matches) != count:
        raise ValueError(f"expected {count} match starts on each seat, got {len(host_matches)} host "
                         f"and {len(guest_matches)} guest")
    host_results = len(re.findall(HOST_RESULT_PREFIX, host, re.M))
    guest_results = len(re.findall(GUEST_RESULT_PREFIX, guest, re.M))
    if host_results != count or guest_results != count:
        raise ValueError(f"expected {count} final results per seat, got {host_results} host and {guest_results} guest")
    for index, (host_match, guest_match) in enumerate(zip(host_matches, guest_matches), 1):
        try:
            result, guest_tick = verify(host_match, guest_match, **rules)
            if guest_tick < int(result[6]):
                raise ValueError("guest result predates the host result")
            if index < count:
                next_start = re.match(HOST_START, host_matches[index], re.M)
                if guest_tick >= int(next_start[1]):
                    raise ValueError("guest result belongs after the next match started")
                votes = re.findall(r"^arena rematch ready side=([01]) frame=\d+$", host_match[result.end():], re.M)
                if set(votes) != {"0", "1"}:
                    raise ValueError("expected both fighters to confirm the rematch after the result")
        except ValueError as error:
            raise ValueError(f"match {index}: {error}") from error


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host", type=Path)
    parser.add_argument("guest", type=Path)
    parser.add_argument("--fighters", nargs=2, metavar=("HOST_FIGHTER", "GUEST_FIGHTER"),
                        help="require both logs to confirm the specified fighter in each seat")
    parser.add_argument("--require-exchange", action="store_true", help="require landed hits from both fighters")
    parser.add_argument("--require-guest-stick", action="store_true",
                        help="require the host to see a stock guest move in two opposing stick directions")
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
    parser.add_argument("--require-critical-heal", choices=("host", "guest"),
                        help="require lethal hits to leave this fighter at 1 HP before and after a heal")
    parser.add_argument("--rematches", type=int,
                        help="verify exactly this many single-round rematches after the first match")
    args = parser.parse_args()
    if args.rematches is not None and args.rematches < 0:
        parser.error("--rematches must be zero or greater")
    if args.require_critical_heal and not args.critical:
        parser.error("--require-critical-heal requires --critical")
    host, guest = args.host.read_text(), args.guest.read_text()
    if args.fighters:
        verify_matchup(host, guest, args.fighters)
    rules = dict(require_exchange=args.require_exchange, round_seconds=args.round_seconds,
                 hp_preset=args.hp_preset, critical=args.critical, require_defense=args.require_defense,
                 require_reconnect=args.require_reconnect, require_guest_stick=args.require_guest_stick,
                 require_critical_heal=args.require_critical_heal)
    if args.rematches is None:
        verify(host, guest, **rules)
    else:
        verify_rematches(host, guest, args.rematches, **rules)
