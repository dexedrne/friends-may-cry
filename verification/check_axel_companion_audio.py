"""Check the voice bank and motion triggers from a Windows playtest ZIP."""
import argparse
from pathlib import Path
import sys
from zipfile import ZipFile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'pc/tools'))
from build_axel_guest import AXEL_VOICE, CAMPAIGN_VOICE, COMBAT_CALLS, companion_voice, directory, events, get


def check(archive, require_finisher=False):
    with ZipFile(archive) as pack:
        base = pack.read('remastered/obj/N_PO010_RTN.a.us/voice/battle/us/xion')
        voice = pack.read(AXEL_VOICE)
        if voice == base or voice != companion_voice(base, pack.read(CAMPAIGN_VOICE)):
            raise ValueError('Axel companion recordings do not match the campaign mapping')
        for name in ('MP_AXEL_RTN', 'MP_AXEL_DISC'):
            bank = pack.read(f'obj/{name}.mset')
            for slot in range(201, 207):
                motion = get(bank, slot)
                trigger = next(i for i, row in enumerate(directory(motion)) if row[0] == 16)
                ranges, frames = events(get(motion, trigger))
                if require_finisher and slot == 206:
                    finisher = ([0, 63], 3, (0,)) if name == 'MP_AXEL_RTN' else ([43, 63], 10, (435, 1))
                    if finisher not in ranges:
                        raise ValueError(f'{name} slot 206 finisher timing is missing {finisher}')
                if name == 'MP_AXEL_DISC' and slot <= 203:
                    contacts = [(tuple(times), op, args) for times, op, args in ranges if op in (10, 33)]
                    expected_contact = {
                        201: ((14, 23), 10, (158, 1)),
                        202: ((12, 22), 10, (159, 1)),
                        203: ((14, 28), 10, (194, 1))
                    }[slot]
                    if contacts != [expected_contact]:
                        raise ValueError(f'{name} slot {slot} ground contacts {contacts}')
                calls = [(tick, args) for (tick,), op, args in frames if op in (13, 14)]
                expected = []
                if name == 'MP_AXEL_RTN' and slot in COMBAT_CALLS:
                    tick, cue = COMBAT_CALLS[slot]
                    expected = [(tick, (cue, 0))]
                if calls != expected:
                    raise ValueError(f'{name} slot {slot} voice triggers {calls}, expected {expected}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archive', type=Path)
    parser.add_argument('--require-finisher', action='store_true')
    args = parser.parse_args()
    check(args.archive, args.require_finisher)
    print('Axel companion voice bank and all six body and weapon combo slots passed.')
