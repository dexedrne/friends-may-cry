"""Check Roxas's aerial opener and link (attacks 201 and 199) on grounded and airborne Arena targets.

In the story, the P_EX020 party script gives both attacks reaction 3 and knockback 50 against a grounded
target, and reaction 4 and knockback 10 against an airborne one. Arena gives Roxas's contact a private
row with the same values, and builds both attacks outside the opponent's hit lock (attack group 0xff).
Pass the full native logs. Each dummy contact is classified by the defender's air flag in the
`combo dummy move=... air=ATTACKER,DEFENDER` line on the hit frame. When the runtime logs `arena reaction`
for the same frame, its reaction, knockback and air flag are checked too, and the summary says whether the
contact was applied. A contact is applied when its `arena reaction` line shows lock=0 and ignored=0; any other
lock value means the dummy's hit lock suppressed the reaction. A drill passed with --ground-applied (the shipped
grounded drill or a clean-contact drill) must have at least one grounded 201/199 contact, and every one of them
must be applied with reaction 3 and knockback 50. The campaign control must keep 201, 199 and 133 at 50, 50 and
15 on each of two Hollow Bastion enemies.

Exit status: 0 when every requested check passes, 1 when a check fails, 2 when a log cannot support it.
"""
import argparse
from collections import defaultdict
import gzip
from pathlib import Path
import re
import sys

AERIAL = {201: 724, 199: 728}
FIELD = re.compile(r"(\w+)=(-?\w+)")
REACTION = re.compile(r"arena reaction attack=(\d+) motion=(\d+) reaction=(\d+) remapped=(\d+) push=(-?\d+) "
                      r"lock=(\d) ignored=(\d) air=([01]) frame=(\d+)$")


class Unusable(Exception):
    pass


def text_of(path):
    path = Path(path)
    if path.suffix == ".gz":
        with gzip.open(path, "rt", errors="replace") as file:
            return file.read()
    return path.read_text(errors="replace")


def read(path, setup=None):
    text = text_of(path)
    if not re.search(r"^kh: route: all \d+ steps done", text, re.M):
        raise Unusable(f"{path}: the route did not finish")
    if re.search(r"^kh: fatal", text, re.M | re.I):
        raise Unusable(f"{path}: the runtime logged a fatal error")
    if setup and not re.search(setup, text, re.M):
        raise Unusable(f"{path}: missing setup line /{setup}/")
    return text


def fields(line):
    return {key: int(value) if re.fullmatch(r"-?\d+", value) else value for key, value in FIELD.findall(line)}


def dummy_contacts(text):
    """Return Roxas's 201/199 dummy contacts with the air flags, HP change and reaction logged on that frame."""
    lines = text.splitlines()
    contacts = []
    for index, line in enumerate(lines):
        if not line.startswith("dummy Roxas hit "):
            continue
        hit = fields(line)
        if hit.get("id") not in AERIAL:
            continue
        air = damage = reaction = None
        for after in lines[index + 1:index + 40]:
            if after.startswith("dummy Roxas hit "):
                break
            move = re.match(r"combo dummy move=(\d+) style=\d+ frame=(\d+) air=([01]),([01]) ", after)
            if move and (int(move[1]), int(move[2])) == (hit["motion"], hit["frame"]):
                air = (int(move[3]), int(move[4]))
            scored = re.match(r"arena damage target=1 amount=(\d+) remaining=(\d+)$", after)
            if scored and damage is None:
                damage = (int(scored[1]), int(scored[2]))
            seen = REACTION.match(after)
            if seen and (int(seen[1]), int(seen[9])) == (hit["id"], hit["frame"]):
                reaction = dict(zip(("reaction", "remapped", "push", "lock", "ignored", "air"),
                                    (int(value) for value in seen.groups()[2:8])))
        contacts.append(dict(hit, air=air, scored=damage, seen=reaction))
    return contacts


def is_applied(seen):
    """The one definition of an applied contact: an `arena reaction` line with lock=0 and ignored=0."""
    return seen is not None and seen["lock"] == 0 and not seen["ignored"]


def describe(contact):
    text = f"{contact['id']}@{contact['frame']} push={contact['push']}"
    seen = contact["seen"]
    if seen:
        state = "ignored" if seen["ignored"] else "applied" if is_applied(seen) else "locked"
        text += f" reaction={seen['reaction']}->{seen['remapped']} {state}"
    return text + (f" -{contact['scored'][0]}HP" if contact["scored"] else "")


def expect_branch(contacts, defender_air, knockback, reaction, require_reaction, label, require_both=True):
    """Every 201/199 contact with this defender state must use the branch's knockback and reaction."""
    chosen = [c for c in contacts if c["air"] == (1, defender_air)]
    problems = []
    for attack, motion in AERIAL.items():
        rows = [c for c in chosen if c["id"] == attack]
        if not rows and require_both:
            raise Unusable(f"{label}: no attack {attack} contact with air=1,{defender_air}")
        for c in rows:
            where = f"attack {attack} frame {c['frame']}"
            if c["motion"] != motion:
                problems.append(f"{where}: motion {c['motion']}, expected {motion}")
            if c["push"] != knockback:
                problems.append(f"{where}: knockback {c['push']}, expected {knockback}")
            seen = c["seen"]
            if seen:
                if seen["ignored"]:
                    problems.append(f"{where}: Arena ignored the impact")
                elif seen["reaction"] != reaction:
                    problems.append(f"{where}: reaction {seen['reaction']}, expected {reaction}")
                if seen["push"] != knockback:
                    problems.append(f"{where}: the victim read knockback {seen['push']}, expected {knockback}")
                if seen["air"] != defender_air:
                    problems.append(f"{where}: the victim was air={seen['air']} when it received the hit")
            elif require_reaction:
                problems.append(f"{where}: no `arena reaction` line for this contact")
            if not c["scored"] or c["scored"][0] <= 0 or c["damage"] <= 0:
                problems.append(f"{where}: no positive Arena damage on the hit frame")
    targets = {c["target"] for c in chosen}
    if chosen and len(targets) != 1:
        problems.append(f"expected one dummy target, saw {sorted(targets)}")
    return problems, ", ".join(describe(c) for c in chosen)


def applied_grounded(contact, args):
    """An applied grounded contact with the grounded reaction and knockback in its reaction line."""
    seen = contact["seen"]
    return (contact["air"] == (1, 0) and is_applied(seen) and seen["air"] == 0
            and seen["reaction"] == args.ground_reaction and seen["push"] == args.ground_knockback)


def check_dummy(path, args, defender_air, require_applied=False):
    label = f"{'air' if defender_air else 'ground'} {path}"
    contacts = dummy_contacts(read(path, r"^practice player=Roxas cpu=\S+ level=\d+"))
    unknown = [c["frame"] for c in contacts if c["air"] is None]
    if unknown:
        raise Unusable(f"{label}: no combo dummy air line on hit frames {unknown}")
    grounded_attacker = [c["frame"] for c in contacts if c["air"][0] != 1]
    if grounded_attacker:
        raise Unusable(f"{label}: 201/199 landed with Roxas grounded on frames {grounded_attacker}")
    branch = lambda air: (args.air_knockback, args.air_reaction) if air else (args.ground_knockback, args.ground_reaction)
    problems, summary = expect_branch(contacts, defender_air, *branch(defender_air), args.require_reaction, label)
    # The other defender state can also occur in the same replay. Those contacts must keep their own branch.
    other = 1 - defender_air
    if any(c["air"] == (1, other) for c in contacts):
        extra, extra_summary = expect_branch(contacts, other, *branch(other), args.require_reaction, label,
                                             require_both=False)
        problems += [f"(air=1,{other}) {problem}" for problem in extra]
        summary += f" | also air=1,{other}: {extra_summary}"
    if require_applied:
        grounded = [c for c in contacts if c["air"] == (1, 0)]
        held = [c for c in grounded if not applied_grounded(c, args)]
        summary += f"; applied {len(grounded) - len(held)} of {len(grounded)} grounded contacts"
        for c in held:
            problems.append(f"attack {c['id']} frame {c['frame']}: not applied (needs an `arena reaction` line with "
                            f"lock=0, ignored=0, reaction {args.ground_reaction} and knockback {args.ground_knockback})")
    return problems, f"air=1,{defender_air}: {summary}"


def check_campaign(path, args):
    text = read(path)
    hits = re.findall(r"^campaign Roxas hit motion=(724|728|732) (.*)$", text, re.M)
    by_target = defaultdict(list)
    for motion, rest in hits:
        hit = fields(rest)
        if hit.get("damage", 0) > 0:
            by_target[hit["target"]].append((int(motion), hit["id"], hit["push"]))
    expected = [(724, 201, args.campaign_knockback), (728, 199, args.campaign_knockback), (732, 133, 15)]
    problems = []
    if len(by_target) != 2:
        problems.append(f"expected two story enemies, saw {len(by_target)}")
    for target, rows in by_target.items():
        if rows != expected:
            problems.append(f"target {target}: {rows} != {expected}")
    if re.search(r"^arena reaction ", text, re.M):
        problems.append("the story replay logged an Arena reaction line")
    return problems, "; ".join(f"{t}: {rows}" for t, rows in by_target.items())


def check_gauntlet(path, args):
    text = read(path, r"^level-one gauntlet 1/3 cpu=Axel \(Boss\) level=1 exp=0 hp=20,24$")
    result = "arena round 1 finished result=2 hp=20,0 score=1,0"
    larxene = "level-one gauntlet 2/3 cpu=Larxene level=1 exp=0 hp=20,36"
    if result not in text or larxene not in text:
        return [f"missing `{result}` or `{larxene}`"], ""
    before, after = text.split(result, 1)
    late = after.split(larxene, 1)[0]
    foe = [int(x) for x in re.findall(r"^arena damage target=1 amount=\d+ remaining=(\d+)$", before, re.M)]
    player = re.findall(r"^arena damage target=0 ", before, re.M)
    problems = []
    if not foe or foe[-1] != 0 or foe != sorted(foe, reverse=True):
        problems.append(f"Axel HP did not fall monotonically to 0: {foe}")
    if args.gauntlet_contacts and len(foe) != args.gauntlet_contacts:
        problems.append(f"{len(foe)} scoring contacts before the result, expected {args.gauntlet_contacts}")
    if player:
        problems.append(f"Roxas took damage before the result ({len(player)} lines)")
    if re.search(r"^arena damage ", late, re.M):
        problems.append("HP changed between the result and Larxene's entry")
    late_hits = re.findall(r"^gauntlet Roxas hit .*$", late, re.M)
    if not late_hits:
        problems.append("no late Roxas contact after the result: the transition control was not exercised")
    rows = [fields(h) for h in re.findall(r"^gauntlet Roxas hit (.*)$", before, re.M)]
    summary = (f"Axel HP {foe}; contacts " + ", ".join(f"{r['motion']}/{r['id']}/push={r['push']}" for r in rows)
               + f"; late contacts {len(late_hits)}")
    return problems, summary


def report_versus(path):
    text = text_of(path)
    rows = re.findall(r"^arena hit side=(\d) motion=(724|728) attack=(201|199) push=(-?\d+) hp_loss=(\d+) frame=(\d+)$",
                      text, re.M)
    seen = [REACTION.match(line) for line in text.splitlines() if line.startswith("arena reaction ")]
    applied = sum(1 for s in seen if s and is_applied({"lock": int(s[6]), "ignored": int(s[7])}))
    summary = ", ".join(f"side{s} {m}/{a} push={p} -{h}HP@{f}" for s, m, a, p, h, f in rows) or "no 201/199 arena hit rows"
    if seen:
        summary += f"; {len(seen)} reaction lines, {applied} applied"
    return [], summary


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--ground", type=Path, help="grounded dummy replay (roxas-grounded-dummy-aerial.route)")
    parser.add_argument("--ground-applied", type=Path, action="append", default=[], metavar="LOG",
                        help="grounded replay (roxas-grounded-dummy-aerial.route, or the -clean-201 / -clean-199 routes): "
                             "the grounded checks, plus every grounded 201/199 contact applied (lock=0, ignored=0) with the "
                             "grounded reaction and knockback in its `arena reaction` line; repeatable")
    parser.add_argument("--air", type=Path, help="Air Reset replay (roxas-air-reset.route)")
    parser.add_argument("--campaign", type=Path, help="Hollow Bastion replay (roxas-campaign-aerial.route)")
    parser.add_argument("--gauntlet", type=Path, help="Level 1 Gauntlet opener (roxas-gauntlet-aerial.route)")
    parser.add_argument("--report-versus", type=Path, action="append", default=[],
                        help="print 201/199 `arena hit` rows from a native host log (no assertion)")
    parser.add_argument("--ground-knockback", type=int, default=50)
    parser.add_argument("--air-knockback", type=int, default=10)
    parser.add_argument("--campaign-knockback", type=int, default=50)
    parser.add_argument("--ground-reaction", type=int, default=3)
    parser.add_argument("--air-reaction", type=int, default=4)
    parser.add_argument("--require-reaction", action="store_true",
                        help="fail when a dummy contact has no `arena reaction` line")
    parser.add_argument("--gauntlet-contacts", type=int, default=6, help="scoring contacts before the KO; 0 = any")
    args = parser.parse_args()
    checks = [("ground", args.ground, lambda p: check_dummy(p, args, 0)),
              ("air", args.air, lambda p: check_dummy(p, args, 1)),
              ("campaign", args.campaign, lambda p: check_campaign(p, args)),
              ("gauntlet", args.gauntlet, lambda p: check_gauntlet(p, args))]
    checks += [("ground-applied", path, lambda p: check_dummy(p, args, 0, require_applied=True))
               for path in args.ground_applied]
    checks += [("versus", path, report_versus) for path in args.report_versus]
    if not any(path for _, path, _ in checks):
        parser.error("pass at least one log")
    status = 0
    for name, path, check in checks:
        if not path:
            continue
        try:
            problems, summary = check(path)
        except Unusable as error:
            print(f"UNUSABLE {name}: {error}")
            status = max(status, 2)
            continue
        except (OSError, KeyError, ValueError) as error:
            print(f"UNUSABLE {name}: {path}: {error!r}")
            status = max(status, 2)
            continue
        verdict = "REPORT" if name == "versus" else "FAIL" if problems else "PASS"
        print(f"{verdict} {name}: {summary}")
        for problem in problems:
            print(f"  - {problem}")
        if problems:
            status = max(status, 1)
    return status


if __name__ == "__main__":
    sys.exit(main())
