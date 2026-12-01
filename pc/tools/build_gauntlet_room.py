"""Build Sandlot with a separate battle program for the Level 1 Gauntlet finale."""
import argparse
from pathlib import Path
import struct
from zipfile import ZipFile

BATTLE = (13, b'btl\0')
DUO = (12, b'duo1')
FINALE = 0x7e
END = b'\xff\xff\0\0'


def members(data):
    count, = struct.unpack_from('<I', data, 4)
    table = {}
    for i in range(count):
        row = 16 + 16 * i
        kind, name, offset, size = struct.unpack_from('<I4sII', data, row)
        if (kind, name) in table or offset + size > len(data):
            raise ValueError('Invalid or duplicate Sandlot archive member')
        table[kind, name] = (row, data[offset:offset + size])
    return table


def programs(data):
    table = {}
    offset = 0
    while data[offset:offset + 4] != END:
        number, size = struct.unpack_from('<HH', data, offset)
        if number in table or size < 4 or size % 4 or offset + size > len(data):
            raise ValueError('Invalid Sandlot battle program')
        table[number] = data[offset + 4:offset + size]
        offset += size
    if offset + 4 != len(data):
        raise ValueError('Trailing battle program data')
    return table


def build(stock, native):
    regular, duo = members(stock), members(native)
    if duo.keys() != regular.keys() | {DUO} or DUO in regular:
        raise ValueError('Expected the native gauntlet to add only duo1')
    if any(regular[k][1] != duo[k][1] for k in regular if k != BATTLE):
        raise ValueError('Campaign and gauntlet room data differ outside the battle program')
    row, _ = duo[BATTLE]
    stock_script = regular[BATTLE][1]
    existing = programs(stock_script)
    spawn = struct.pack('<HH4s', 0, 1, b'duo1')
    if FINALE in existing or existing.get(2) != b'' or programs(duo[BATTLE][1]) != {**existing, 2: spawn}:
        raise ValueError('Unexpected encounter scripts')
    script = stock_script[:-4] + struct.pack('<HH', FINALE, 4 + len(spawn)) + spawn + END
    out = bytearray(native)
    out.extend(bytes(-len(out) % 128))
    struct.pack_into('<II', out, row + 8, len(out), len(script))
    out.extend(script)
    return out


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('openkh_zip', type=Path)
    parser.add_argument('native_duo_room', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    with ZipFile(args.openkh_zip) as archive:
        stock = archive.read('ard/us/tt04.ard')
    args.output.write_bytes(build(stock, args.native_duo_room.read_bytes()))
