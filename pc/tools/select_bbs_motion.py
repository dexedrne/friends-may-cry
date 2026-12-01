"""List a BBS PAM's clips or copy one clip into a new single-motion PAM."""
import argparse
from pathlib import Path
import struct


def read_entries(data):
    if len(data) < 16 or data[:4] != b"PAM\0":
        raise ValueError("expected a Birth by Sleep PAM file")
    count, = struct.unpack_from("<I", data, 4)
    end = 16 + count * 16
    if end > len(data):
        raise ValueError("truncated animation directory")
    entries = list(struct.iter_unpack("<I12s", data[16:end]))
    for offset, _ in entries:
        if not end <= offset <= len(data) - 12:
            raise ValueError(f"animation header outside file at {offset}")
    return entries


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pam", type=Path)
    parser.add_argument("--clip", type=int, help="zero-based clip number")
    parser.add_argument("--out", type=Path, help="new PAM file for the selected clip")
    args = parser.parse_args()
    if (args.clip is None) != (args.out is None):
        parser.error("supply --clip and --out together")
    try:
        data = args.pam.read_bytes()
        entries = read_entries(data)
        if args.clip is None:
            print("index\tname\tframes\tfps\tbones")
            for index, (offset, name) in enumerate(entries):
                fps, bones, frames = struct.unpack_from("<B3xBxH", data, offset + 2)
                label = name.partition(b"\0")[0].decode("ascii", errors="backslashreplace")
                print(f"{index}\t{label}\t{frames}\t{fps}\t{bones}")
        else:
            if not 0 <= args.clip < len(entries):
                raise ValueError("clip index outside animation directory")
            start, name = entries[args.clip]
            end = min((offset for offset, _ in entries if offset > start), default=len(data))
            header = data[:4] + struct.pack("<I", 1) + data[8:16]
            result = header + struct.pack("<I12s", 32, name) + data[start:end]
            with args.out.open("xb") as output:
                output.write(result)
    except (OSError, ValueError) as error:
        parser.exit(1, f"{parser.prog}: {error}\n")


if __name__ == "__main__":
    main()
