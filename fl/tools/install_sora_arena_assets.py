"""Install native Sora Arena assets from a clean English Steam KH2 extraction."""

import argparse
import hashlib
from pathlib import Path


# Stock base-form files verified with Sora's native Practice and Versus routes.
STOCK = {
    "mdlx": "02ff7e31aaabe50f77963321e8f81a0072fee9eb507a10f70a426c17fc06ba50",
    "mset": "a99e71894444e1089430d8bdf94150392d65724ba7fd9610e53947ee7da1e62a",
    "a.us": "ddbb877b6d02dedcabb4ae5652b2d18ca9153e333dafe1de427a4b86459b419c",
}


def install(stock_data, documents):
    assets = {}
    for suffix, checksum in STOCK.items():
        donor = stock_data / "obj" / f"P_EX100.{suffix}"
        data = donor.read_bytes()
        if hashlib.sha256(data).hexdigest() != checksum:
            raise ValueError(f"{donor} differs from the supported stock file. Use the clean English Steam extraction.")
        assets[f"AR_SORA.{suffix}"] = data

    destination = documents / "rmc" / "obj"
    destination.mkdir(parents=True, exist_ok=True)
    existing = list(destination.iterdir())
    pending = {}
    for name, data in assets.items():
        matches = [path for path in existing if path.name.casefold() == name.casefold()]
        if not matches:
            pending[destination / name] = data
        elif len(matches) != 1 or not matches[0].is_file() or matches[0].read_bytes() != data:
            raise ValueError(f"An existing {name} override differs. Use a fresh Arena Pack copy for these stock assets.")

    created = []
    try:
        for path, data in pending.items():
            with path.open("xb") as output:
                created.append(path)
                output.write(data)
    except BaseException:
        for path in created:
            path.unlink(missing_ok=True)
        raise
    return len(created), destination


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stock_data", type=Path, help="clean English Steam data directory containing obj/")
    parser.add_argument("documents", type=Path, help="native app Documents directory or a local copy")
    args = parser.parse_args()
    try:
        count, path = install(args.stock_data, args.documents)
    except (OSError, ValueError) as error:
        parser.exit(1, f"{error}\n")
    print(f"Sora's three Arena assets are ready in {path} ({count} files installed).")
