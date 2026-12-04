"""Check guest Xion holding Attack across a mid-combo reconnect against host Axel."""
import argparse
import re
from pathlib import Path

from check_versus_result import HOST_START, verify, verify_matchup


def reconnect(log, seat):
    states = re.findall(rf"^arena connection (paused|recovering|resumed) role={seat} frame=(\d+)$", log, re.M)
    if [state for state, _ in states] != ["paused", "recovering", "resumed"]:
        raise ValueError(f"{seat} did not complete one reconnect: {states}")
    pause, recovering, resume = (int(frame) for _, frame in states)
    if not pause < recovering < resume:
        raise ValueError(f"{seat} reconnect frames are out of order")
    return pause, resume


def wait_frame(log, duration):
    frames = re.findall(rf"^kh: route: step .* `@wait frames {duration}` met at game frame (\d+) ", log, re.M)
    if len(frames) != 1:
        raise ValueError(f"expected one {duration}-frame wait from the guest reconnect route")
    return int(frames[0])


def check(host, guest):
    verify_matchup(host, guest, ("Axel", "Xion"))
    end, guest_tick = verify(host, guest, round_seconds=30, require_reconnect=True)
    if guest_tick < int(end[6]) or not all(
        re.search(r"^kh: route: all \d+ steps done", log, re.M) for log in (host, guest)
    ):
        raise ValueError("expected both complete input routes and the guest's final host snapshot")

    pause, resume = reconnect(host, "host")
    start = int(re.search(HOST_START, host, re.M)[1])
    if int(end[6]) - start - (resume - pause) != 30 * 60:
        raise ValueError("expected exactly 30 seconds of active round time")
    guest_pause, guest_resume = reconnect(guest, "guest")
    held = re.findall(r"^arena guest reconnect held buttons=([0-9a-f]+) frame=(\d+)$", guest, re.M)
    if len(held) != 1 or int(held[0][1]) != guest_resume or (int(held[0][0], 16) & 0x2000) == 0:
        raise ValueError("Attack was not held and suppressed when guest controls resumed")
    aerial_frames = re.findall(r"^arena guest air motion=20[456] frame=(\d+)$", guest, re.M)
    if any(int(frame) >= guest_resume for frame in aerial_frames):
        raise ValueError("the guest replayed an interrupted aerial motion after resuming")
    hold = wait_frame(guest, 60) + 1
    fresh = wait_frame(guest, 33) + 1
    if not guest_pause <= hold < guest_resume < fresh - 33:
        raise ValueError("the guest must start holding Attack during the outage and release it after resuming")

    taps = re.findall(r"^arena guest attack tap seq=(\d+) frame=(\d+)$", guest, re.M)
    accepted = re.findall(r"^arena quick guest input=F seq=(\d+) frame=(\d+)$", host, re.M)
    if len(taps) != 2 or [seq for seq, _ in taps] != [seq for seq, _ in accepted] or taps[0][0] == taps[1][0]:
        raise ValueError("expected the host to accept exactly the guest's two fresh Attack taps")
    if int(taps[0][1]) >= guest_pause or not fresh <= int(taps[1][1]) <= fresh + 3:
        raise ValueError("the second Attack must come from the fresh press after release")

    requests = re.findall(r"^duel requested (\w+) tick=(\d+) .* prior_motion=(\d+)$", host, re.M)
    if len(requests) != 2 or [r[0] for r in requests] != ["atk_combo_a", "atk_combo_g"] or requests[0][2] not in ("3", "4"):
        raise ValueError("expected one aerial request followed by one grounded request")
    air, ground = (int(r[1]) for r in requests)
    if not int(accepted[0][1]) <= air < pause < resume < int(accepted[1][1]) <= ground:
        raise ValueError("the requests must follow their accepted inputs on opposite sides of the pause")

    hits = [tuple(map(int, row)) for row in re.findall(
        r"^arena hit side=1 motion=(\d+) attack=(\d+) push=-?\d+ hp_loss=(\d+) frame=(\d+)$", host, re.M)]
    hit_frames = [row[3] for row in hits]
    if hit_frames != sorted(set(hit_frames)):
        raise ValueError("contacts must advance in frame order")
    before = [(m, a, damage) for m, a, damage, frame in hits if air < frame < pause]
    after = [(m, a, damage) for m, a, damage, frame in hits if ground < frame]
    if before not in ([(204, 195, 6)], [(204, 195, 6), (205, 196, 5)]):
        raise ValueError("the interruption must cut off the first aerial before its finisher")
    if after != [(201, 158, 6), (202, 159, 5), (203, 194, 12)] or len(hits) != len(before) + len(after):
        raise ValueError("unexpected contact during the interruption or the fresh ground combo")
    damage = [int(n) for n in re.findall(r"^arena damage target=0 amount=(\d+) ", host, re.M)]
    if damage != [row[2] for row in hits] or (int(end[2]), int(end[3])) != (360 - sum(damage), 360):
        raise ValueError("the final HP must account for the confirmed aerial and grounded contacts")
    print(f"Confirmed {sum(row[2] for row in before)} aerial damage before the pause and 23 from the fresh ground combo.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host", type=Path)
    parser.add_argument("guest", type=Path)
    args = parser.parse_args()
    check(args.host.read_text(), args.guest.read_text())
