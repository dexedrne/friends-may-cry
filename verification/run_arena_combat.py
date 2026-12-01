"""Run the native Arena combat fixture with its initial guest movement input."""
import argparse
import os
from pathlib import Path
import socket
import subprocess


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    args = parser.parse_args()
    guest, host = socket.socketpair(type=socket.SOCK_DGRAM)
    with guest, host:
        guest.sendall(b"D")
        fd = host.fileno()
        environment = dict(os.environ, KHNMC_SELFTEST_ONLY="coop", KHNMC_COOP_FD=str(fd))
        return subprocess.run([args.runtime.resolve(), "--selftest"], env=environment, pass_fds=(fd,)).returncode


if __name__ == "__main__":
    raise SystemExit(main())
