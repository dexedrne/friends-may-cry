"""Build the Arena title label from the Friends OpenKH 0.1.1 title atlases."""
import argparse
from io import BytesIO
from pathlib import Path
import struct
from zipfile import ZipFile

from PIL import Image


TITLES = ("title", "rmcsc", "rmc01", "rmc12", "rmc34")


def label_atlas(sheet, english):
    scale = sheet.width // 256
    if not scale or sheet.size != (256 * scale, 256 * scale):
        raise ValueError("Unsupported title atlas dimensions")
    english = english.resize(sheet.size, Image.Resampling.LANCZOS)

    # Copy the glyphs already used in MULTIPLAYER and NEW GAME.
    letters = {"N": (2, 37, 15)}
    left = 2
    for letter, width in zip("MULTIPLAYER", (17, 15, 13, 15, 5, 14, 13, 15, 14, 14, 14)):
        letters[letter] = (left, 83, width)
        left += width + 2

    for top in (80, 209):
        sheet.paste((0, 0, 0, 0), (0, top * scale, 200 * scale, (top + 21) * scale))
        left = 2
        for letter in "ARENA":
            x, y, width = letters[letter]
            glyph = english.crop((x * scale, y * scale, (x + width) * scale, (y + 16) * scale))
            sheet.paste(glyph, (left * scale, (top + 3) * scale))
            left += width + 2
    return sheet


def title_bar(data):
    bar = bytearray(data)
    atlas, size = struct.unpack_from("<II", bar, 40)
    if bar[:4] != b"BAR\1" or bar[atlas+size:atlas+size+4] != b"RCE4":
        raise ValueError("Expected the four-row Friends title layout")
    count, = struct.unpack_from("<I", bar, atlas+12)
    sheets = []
    for slot in range(8, min(12, count)):
        offset, length = struct.unpack_from("<II", bar, atlas+16+8*slot)
        if length != 64 + 256*256*4 or offset+length > size:
            raise ValueError("Unexpected title texture in BAR")
        first = atlas+offset+64
        last = atlas+offset+length
        sheets.append((first, last, Image.frombytes("RGBA", (256, 256), bar[first:last])))
    if not sheets:
        raise ValueError("Missing title word atlas")
    english = sheets[0][2].copy()
    for first, last, sheet in sheets:
        bar[first:last] = label_atlas(sheet, english).tobytes()
    return bar


def build(archive, output):
    output.mkdir()
    with ZipFile(archive) as source:
        for title in TITLES:
            name = f"menu/us/{title}.2ld"
            dest = output / name
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(title_bar(source.read(name)))

            folder = f"remastered/{name}"
            english = Image.open(BytesIO(source.read(f"{folder}/-8.png"))).convert("RGBA")
            (output / folder).mkdir(parents=True)
            for slot in range(8, 12):
                name = f"{folder}/-{slot}.png"
                with Image.open(BytesIO(source.read(name))) as sheet:
                    label_atlas(sheet.convert("RGBA"), english).save(output / name)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    build(args.archive, args.output)
