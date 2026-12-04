"""Interrupt one seat for 1.6 seconds after Xion's 6-HP opener in a 360-HP duel."""
import argparse
from pathlib import Path
import socket
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "pc/net"))
from relay import PORT, Relay, serve


class XionReconnectRelay(Relay):
    def __init__(self, seat):
        super().__init__()
        self.direction = b"H" if seat == "host" else b"G"
        self.room = None
        self.resume_at = 0

    def route(self, data, address, now):
        dest = super().route(data, address, now)
        if dest is None:
            return None
        code = data[2:18]
        # Wide live snapshot with the high HP bit set for each fighter.
        if (self.room is None and data[:2] == b"H1" and data[32] == 0x59
                and (data[48], data[64]) == (354 & 0xff, 360 & 0xff)):
            self.room = code
            self.resume_at = now + 1.6
            print("Interrupting traffic after Axel reached 354 HP", flush=True)
        if code == self.room and data[:1] == self.direction and now < self.resume_at:
            return None
        return dest


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("seat", choices=("host", "guest"), help="outgoing traffic to interrupt")
    parser.add_argument("--bind", default="127.0.0.1")
    parser.add_argument("--port", default=PORT, type=int)
    args = parser.parse_args()
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
        sock.bind((args.bind, args.port))
        serve(sock, XionReconnectRelay(args.seat))
