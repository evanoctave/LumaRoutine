"""Black-box tests for tallyd. Loopback only; no root; standard library only."""
import os
import select
import signal
import socket
import struct
import subprocess
import threading
import time
import unittest

BIN = os.path.join(os.path.dirname(__file__), "..", "build", "tallyd")


def frame(payload: bytes) -> bytes:
    return struct.pack(">H", len(payload)) + payload


def recv_exact(sock: socket.socket, n: int) -> bytes:
    data = bytearray()
    while len(data) < n:
        chunk = sock.recv(n - len(data))
        if not chunk:
            raise AssertionError(f"connection closed after {len(data)} of {n} bytes")
        data += chunk
    return bytes(data)


def recv_frame(sock: socket.socket) -> bytes:
    (n,) = struct.unpack(">H", recv_exact(sock, 2))
    return recv_exact(sock, n)


class TallydTest(unittest.TestCase):
    idle_ms = 10000

    def setUp(self):
        self.proc = subprocess.Popen([BIN, "0", str(self.idle_ms)], stdout=subprocess.PIPE,
                                     stderr=subprocess.DEVNULL)
        self.addCleanup(self._stop)
        ready, _, _ = select.select([self.proc.stdout], [], [], 5)
        self.assertTrue(ready, "server printed nothing within 5 s")
        words = self.proc.stdout.readline().split()
        self.assertEqual(words[:1], [b"LISTENING"], "first line must be 'LISTENING <port>'")
        self.port = int(words[1])

    def _stop(self):
        if self.proc.poll() is None:
            self.proc.kill()
        self.proc.wait()
        self.proc.stdout.close()

    def connect(self) -> socket.socket:
        sock = socket.create_connection(("127.0.0.1", self.port), timeout=5)
        self.addCleanup(sock.close)
        return sock

    def ask(self, sock, payload: bytes) -> bytes:
        sock.sendall(frame(payload))
        return recv_frame(sock)


class Protocol(TallydTest):
    def test_ping_echo(self):
        c = self.connect()
        self.assertEqual(self.ask(c, b"\x01hello"), b"\x00hello")
        self.assertEqual(self.ask(c, b"\x01" + b"z" * 511), b"\x00" + b"z" * 511)

    def test_total_is_shared_and_64_bit(self):
        a, b = self.connect(), self.connect()
        add = b"\x02" + struct.pack(">I", 0xFFFFFFFF)
        self.ask(a, add)
        self.assertEqual(self.ask(b, add), b"\x00" + struct.pack(">Q", 2 * 0xFFFFFFFF))
        self.assertEqual(self.ask(a, b"\x03"), b"\x00" + struct.pack(">Q", 2 * 0xFFFFFFFF))

    def test_errors_keep_the_connection(self):
        c = self.connect()
        self.assertEqual(self.ask(c, b"\x7f"), b"\x01")
        self.assertEqual(self.ask(c, b"\x02\x00"), b"\x02")
        self.assertEqual(self.ask(c, b"\x03x"), b"\x02")
        self.assertEqual(self.ask(c, b"\x01ok"), b"\x00ok")

    def test_bad_length_closes(self):
        for header in (b"\x00\x00", b"\x02\x01", b"\xff\xff"):
            c = self.connect()
            c.sendall(header)
            self.assertEqual(c.recv(16), b"", header)


class Stream(TallydTest):
    def test_one_byte_at_a_time(self):
        c = self.connect()
        for byte in frame(b"\x01slow"):
            c.sendall(bytes([byte]))
            time.sleep(0.01)
        self.assertEqual(recv_frame(c), b"\x00slow")

    def test_many_frames_in_one_send(self):
        c = self.connect()
        c.sendall(b"".join(frame(b"\x01%d" % i) for i in range(300)))
        for i in range(300):
            self.assertEqual(recv_frame(c), b"\x00%d" % i)

    def test_stalled_client_does_not_block_others(self):
        stalled = self.connect()
        stalled.sendall(b"\x00\x10\x01ab")
        other = self.connect()
        self.assertEqual(self.ask(other, b"\x01live"), b"\x00live")

    def test_thirty_two_clients(self):
        clients = [self.connect() for _ in range(32)]
        for i, c in enumerate(clients):
            c.sendall(frame(b"\x01%d" % i))
        for i, c in enumerate(clients):
            self.assertEqual(recv_frame(c), b"\x00%d" % i)

    def test_client_that_does_not_read(self):
        hog = self.connect()
        hog.settimeout(30)
        count, payload = 16000, b"\x01" + b"q" * 511
        sender = threading.Thread(target=hog.sendall, args=(frame(payload) * count,), daemon=True)
        sender.start()
        time.sleep(0.5)
        other = self.connect()
        self.assertEqual(self.ask(other, b"\x01live"), b"\x00live")
        for _ in range(count):
            self.assertEqual(recv_frame(hog), b"\x00" + payload[1:])
        sender.join(5)

    def test_rude_disconnect_does_not_kill_server(self):
        for _ in range(20):
            c = self.connect()
            c.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0))
            c.sendall(frame(b"\x01" + b"x" * 500) * 20)
            c.close()
        self.assertEqual(self.ask(self.connect(), b"\x01up"), b"\x00up")
        self.assertIsNone(self.proc.poll())


class Lifetime(TallydTest):
    idle_ms = 600

    def test_idle_connection_is_closed_active_one_is_not(self):
        idle, busy = self.connect(), self.connect()
        idle.sendall(b"\x00\x08\x01")
        for _ in range(8):
            time.sleep(0.2)
            self.assertEqual(self.ask(busy, b"\x01."), b"\x00.")
        idle.settimeout(1)
        self.assertEqual(idle.recv(16), b"")

    def test_listens_on_loopback_only(self):
        with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as probe:
            # Binding another loopback alias on the same port succeeds only if the server
            # did not take the wildcard address. 127.0.0.2 exists on Linux, not on stock macOS.
            try:
                probe.bind(("127.0.0.2", self.port))
            except OSError as exc:
                if exc.errno != 98:  # EADDRINUSE on Linux
                    self.skipTest("127.0.0.2 not available on this host")
                self.fail("port is taken on 127.0.0.2: server bound the wildcard address")

    def test_sigterm_exits_zero(self):
        self.connect()
        self.proc.send_signal(signal.SIGTERM)
        self.assertEqual(self.proc.wait(timeout=3), 0)


if __name__ == "__main__":
    unittest.main()
