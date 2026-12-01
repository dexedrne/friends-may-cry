"""Stage Axel's field models at the shared player rig scale for the OpenKH ZIP."""
import argparse
from pathlib import Path
import struct
from zipfile import ZipFile


def bones(blob):
    if blob[:4] != b'BAR\x01':
        raise ValueError('Expected KH2 BAR')
    count, = struct.unpack_from('<I', blob, 4)
    for kind, _, _, offset, size in struct.iter_unpack('<HH4sII', blob[16:16+16*count]):
        if kind != 4:
            continue
        model = offset + 144
        joints, _, table = struct.unpack_from('<HHI', blob, model+16)
        start = model + table
        if joints not in (228, 229) or start+64*joints > min(len(blob), offset+size):
            raise ValueError('Invalid player skeleton')
        return [memoryview(blob)[i:i+64] for i in range(start, start+64*joints, 64)]
    raise ValueError('Missing model')


def normalize(source, reference):
    output = bytearray(source)
    target, shared = bones(output), bones(reference)
    if len(target) != len(shared):
        raise ValueError('Incompatible fighter rigs')
    root_scale, = struct.unpack_from('<f', target[0], 16)
    if not 1.36 < root_scale < 1.37:
        raise ValueError('Expected enlarged Axel rig')
    corrected = []
    for i, (bone, donor) in enumerate(zip(target, shared)):
        if bone[:16] != donor[:16]:
            raise ValueError('Incompatible joint hierarchy')
        if bone[16:28] != donor[16:28]:
            expected = root_scale if i == 0 else 1/root_scale
            if (any(abs(v-expected) > 1e-5 for v in struct.unpack_from('<3f', bone, 16))
                    or struct.unpack_from('<3f', donor, 16) != (1., 1., 1.)):
                raise ValueError('Unexpected joint scale')
            bone[16:28] = donor[16:28]
            corrected.append(i)
    if corrected not in ([0, 15, 44], [0, 11, 26]):
        raise ValueError('Unexpected compensated joints')
    target[0][52:56] = shared[0][52:56]  # Restore the root height above the floor.
    return output


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archive', type=Path)
    parser.add_argument('staging', type=Path)
    args = parser.parse_args()
    with ZipFile(args.archive) as archive:
        for name in archive.namelist():
            path = Path(name)
            if path.parent != Path('dll/rmc/looks/axel/obj') or not path.match('P_*.mdlx'):
                continue
            fixed = normalize(archive.read(name), archive.read(name.replace('/axel/', '/xion/')))
            dest = args.staging / path
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(fixed)
