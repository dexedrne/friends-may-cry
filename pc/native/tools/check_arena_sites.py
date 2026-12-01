"""Detect Arena calls that would fail the Windows DLL's registered-site lookup."""
from pathlib import Path
import re


def main():
    root = Path(__file__).resolve().parents[1]
    registered = set()
    for path in root.glob("*.sites"):
        for line in path.read_text().splitlines():
            fields = line.partition("#")[0].split()
            if fields:
                registered.add(int(fields[0], 16))
    missing = []
    for name in ("settings.c", "coop_guest.c", "practice_roster.inc"):
        for line_no, line in enumerate((root / name).read_text().splitlines(), 1):
            for value in re.findall(r"\b(?:call4|data_at|rmc_site|rmc_hook)\(\s*(0x[\da-fA-F]+)", line):
                if int(value, 16) not in registered:
                    missing.append(f"{name}:{line_no} uses unregistered site {value}")
    if missing:
        raise SystemExit("\n".join(missing))


if __name__ == "__main__":
    main()
