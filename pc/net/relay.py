"""Two-peer Friends development relay. Both peers send outbound UDP."""
import argparse
import socket
import time

PORT = 39751
HOST_SIZE, GUEST_SIZE = 65, 31
POSE_SIZE, MAGIC_SIZE = HOST_SIZE + 24, 49
HEX = b'0123456789abcdef'
PORT_REBIND_DELAY = 2


class Room:
    def __init__(self, host, now):
        self.host = host
        self.host_seen = now
        self.guest = None
        self.guest_seen = 0


def same_peer(current, candidate, silence):
    return current == candidate or (
        current[0] == candidate[0] and silence >= PORT_REBIND_DELAY
    )


class Relay:
    def __init__(self):
        self.rooms = {}
        self.last_sweep = 0

    def route(self, data, address, now):
        if now - self.last_sweep >= 1:
            self.rooms = {k: r for k, r in self.rooms.items() if now - r.host_seen < 15}
            self.last_sweep = now
        role, code = data[:2], data[2:18]
        if len(code) != 16 or any(c not in HEX for c in code):
            return
        room = self.rooms.get(code)
        if role == b'H1' and len(data) == HOST_SIZE:
            if room is None and len(self.rooms) < 256:
                room = self.rooms[code] = Room(address, now)
            if room and address != room.guest and same_peer(room.host, address, now - room.host_seen):
                room.host = address
                room.host_seen = now
                return room.guest
        if room and room.host == address and (role, len(data)) in ((b'H2', POSE_SIZE), (b'H3', MAGIC_SIZE)):
            room.host_seen = now
            return room.guest
        if role == b'G1' and len(data) == GUEST_SIZE and room and room.host != address:
            if room.guest is None or same_peer(room.guest, address, now - room.guest_seen):
                room.guest = address
                room.guest_seen = now
                return room.host


def serve(sock, relay=None):
    if relay is None:
        relay = Relay()
    while True:
        try:
            data, address = sock.recvfrom(128)
        except ConnectionResetError:
            # Winsock can report an unreachable peer on the next UDP receive.
            continue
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
