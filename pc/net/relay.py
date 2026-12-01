"""Two-peer Friends development relay. Both peers send outbound UDP."""
import argparse
import socket
import time

PORT = 39751
HOST_SIZE, GUEST_SIZE = 65, 31
HEX = b'0123456789abcdef'


class Relay:
    def __init__(self):
        self.rooms = {}
        self.last_sweep = 0

    def route(self, data, address, now):
        if now - self.last_sweep >= 1:
            self.rooms = {k: r for k, r in self.rooms.items() if now - r[2] < 15}
            self.last_sweep = now
        role, code = data[:2], data[2:18]
        if len(code) != 16 or any(c not in HEX for c in code):
            return
        room = self.rooms.get(code)
        if role == b'H1' and len(data) == HOST_SIZE:
            if room is None and len(self.rooms) < 256:
                room = self.rooms[code] = [address, None, now]
            if room and room[0] == address:
                room[2] = now
                return room[1]
        if role == b'H2' and len(data) == HOST_SIZE + 24 and room and room[0] == address:
            return room[1]
        if role == b'G1' and len(data) == GUEST_SIZE and room and room[0] != address:
            if room[1] is None:
                room[1] = address
            if room[1] == address:
                return room[0]


def serve(sock):
    relay = Relay()
    while True:
        data, address = sock.recvfrom(128)
        dest = relay.route(data, address, time.monotonic())
        if dest:
            try:
                sock.sendto(data, dest)
            except OSError:
                continue


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--bind', default='127.0.0.1')
    parser.add_argument('--port', type=int, default=PORT)
    args = parser.parse_args()
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as server:
        server.bind((args.bind, args.port))
        serve(server)
