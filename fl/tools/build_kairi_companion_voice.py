"""Give the native Kairi companion her KH3 battle voice and four combo calls."""
import argparse
from pathlib import Path
import shutil
import sys

from build_kairi_voice import encode, replace_recordings

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "pc/tools"))
from build_axel_guest import add_combat_call, directory, get, replace

CLIPS = (12, 33, 43, 47, 44, 45, 25, 27, 26, 50, 39, 43, 37, 44, 6, 41, 10, 50, 33, 47)
CALLS = {201: (6, 3), 203: (8, 10), 204: (3, 5), 206: (6, 12)}
VOICE = Path("remastered/obj/MP_KAIRI_RTN.a.us/voice/battle/us/xion")


def stage(stock, clips, output):
    original_voice = stock / "remastered/obj/N_PO010_RTN.a.us/voice/battle/us/xion"
    voice = replace_recordings(original_voice.read_bytes(),
                               {clip: encode(clips / f"{clip}.wav") for clip in set(CLIPS)}, CLIPS)
    # The HD loader indexes the voice after the texture entries in this archive.
    source = stock / "obj/N_PO010_RTN.a.us"
    archive = output / "obj/MP_KAIRI_RTN.a.us"
    archive.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(source, archive)
    textures = output / "remastered" / archive.relative_to(output)
    textures.mkdir(parents=True, exist_ok=True)
    for index in range(8):
        name = f"-{index}.dds"
        shutil.copyfile(stock / "remastered/obj/N_PO010_RTN.a.us" / name, textures / name)
    bank = (stock / "obj/N_PO010_RTN.mset").read_bytes()
    changes = {}
    for slot in CALLS:
        motion = get(bank, slot)
        trigger = next(i for i, row in enumerate(directory(motion)) if row[0] == 16 and row[-1])
        changes[slot] = replace(motion, {trigger: add_combat_call(get(motion, trigger), slot, CALLS)})
    for rel, data in ((VOICE, voice), ("obj/MP_KAIRI_RTN.mset", replace(bank, changes))):
        path = output / rel
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stock", type=Path, help="extracted RMC data with the Xion companion")
    parser.add_argument("clips", type=Path, help="numbered English KH3 Battle_Kairi WAVs")
    parser.add_argument("output", type=Path, help="output rmc directory")
    args = parser.parse_args()
    stage(args.stock, args.clips, args.output)
