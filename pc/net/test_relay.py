import unittest
from unittest.mock import Mock

from relay import GUEST_SIZE, HOST_SIZE, MAGIC_SIZE, Relay, serve


CODE = b"abc123abc123abc1"
HOST = b"H1" + CODE + bytes(HOST_SIZE - 18)
POSE = b"H2" + CODE + bytes(HOST_SIZE + 24 - 18)
MAGIC = b"H3" + CODE + bytes(MAGIC_SIZE - 18)
GUEST = b"G1" + CODE + bytes(GUEST_SIZE - 18)


class RelayRebindTest(unittest.TestCase):
    def setUp(self):
        self.relay = Relay()
        self.host = ("192.0.2.1", 40000)
        self.guest = ("192.0.2.2", 40000)
        self.assertIsNone(self.relay.route(HOST, self.host, 10))
        self.assertEqual(self.relay.route(GUEST, self.guest, 10), self.host)

    def test_guest_rebind_keeps_the_room_and_host(self):
        moved_guest = (self.guest[0], 40001)
        self.assertIsNone(self.relay.route(GUEST, moved_guest, 11))
        self.assertEqual(self.relay.route(HOST, self.host, 11), self.guest)
        self.assertIsNone(self.relay.route(GUEST, ("192.0.2.3", 40001), 12))
        self.assertEqual(self.relay.route(GUEST, moved_guest, 12), self.host)
        self.assertEqual(self.relay.route(POSE, self.host, 12), moved_guest)
        self.assertIsNone(self.relay.route(GUEST, self.guest, 12))

    def test_host_rebind_requires_a_regular_host_packet(self):
        moved_host = (self.host[0], 40001)
        self.assertEqual(self.relay.route(GUEST, self.guest, 11), self.host)
        self.assertIsNone(self.relay.route(HOST, moved_host, 11))
        self.assertIsNone(self.relay.route(POSE, moved_host, 12))
        self.assertIsNone(self.relay.route(HOST, ("192.0.2.3", 40001), 12))
        self.assertEqual(self.relay.route(HOST, moved_host, 12), self.guest)
        self.assertEqual(self.relay.route(GUEST, self.guest, 12), moved_host)
        self.assertIsNone(self.relay.route(HOST, self.host, 12))

    def test_active_guest_keeps_its_port(self):
        moved_guest = (self.guest[0], 40001)
        self.assertEqual(self.relay.route(GUEST, self.guest, 11.5), self.host)
        self.assertIsNone(self.relay.route(GUEST, moved_guest, 12))
        self.assertEqual(self.relay.route(HOST, self.host, 12), self.guest)

    def test_active_pose_packets_keep_the_host_port(self):
        moved_host = (self.host[0], 40001)
        self.assertEqual(self.relay.route(POSE, self.host, 11.5), self.guest)
        self.assertIsNone(self.relay.route(HOST, moved_host, 12))
        self.assertEqual(self.relay.route(GUEST, self.guest, 12), self.host)

    def test_magic_snapshot_is_forwarded_only_from_current_host(self):
        self.assertEqual(self.relay.route(MAGIC, self.host, 11), self.guest)
        self.assertIsNone(self.relay.route(MAGIC, self.guest, 11))
        self.assertIsNone(self.relay.route(MAGIC, (self.host[0], 40001), 13))
        self.assertIsNone(self.relay.route(MAGIC[:-1], self.host, 13))
        self.assertEqual(self.relay.route(GUEST, self.guest, 13), self.host)

    def test_host_silence_expires_the_room_even_with_guest_input(self):
        self.assertEqual(self.relay.route(GUEST, self.guest, 24), self.host)
        self.assertIsNone(self.relay.route(GUEST, self.guest, 25))
        self.assertIsNone(self.relay.route(POSE, self.host, 25))
        self.assertIsNone(self.relay.route(HOST, self.host, 25))
        self.assertEqual(self.relay.route(GUEST, self.guest, 25), self.host)

    def test_receive_reset_does_not_stop_the_relay(self):
        sock = Mock()
        sock.recvfrom.side_effect = [
            (HOST, self.host),
            ConnectionResetError,
            (GUEST, self.guest),
            KeyboardInterrupt,
        ]
        with self.assertRaises(KeyboardInterrupt):
            serve(sock)
        sock.sendto.assert_called_once_with(GUEST, self.host)
