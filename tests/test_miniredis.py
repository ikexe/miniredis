
import socket
import subprocess
import time
import unittest
import os

HOST = "127.0.0.1"
PORT = 6379
SERVER = "./build/miniredis"


def encode_command(*args):
    """Convert command arguments into a RESP2 array."""
    result = f"*{len(args)}\r\n"

    for arg in args:
        encoded = str(arg).encode()
        result += f"${len(encoded)}\r\n"
        result += encoded.decode() + "\r\n"

    return result.encode()


class MiniRedisTests(unittest.TestCase):

    @classmethod
    def setUpClass(cls):
        # Remove old snapshot so each test run starts clean.
        if os.path.exists("dump.rdb"):
            os.remove("dump.rdb")

        cls.server = subprocess.Popen(
            [SERVER],
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL
        )

        # Wait until the server accepts connections.
        for _ in range(50):
            try:
                with socket.create_connection((HOST, PORT), timeout=1):
                    break
            except OSError:
                time.sleep(0.1)
        else:
            cls.server.terminate()
            raise RuntimeError("MiniRedis failed to start")

    @classmethod
    def tearDownClass(cls):
        cls.server.terminate()

        try:
            cls.server.wait(timeout=5)
        except subprocess.TimeoutExpired:
            cls.server.kill()
            cls.server.wait()

        if os.path.exists("dump.rdb"):
            os.remove("dump.rdb")

    def setUp(self):
        self.sock = socket.create_connection((HOST, PORT))
        self.sock.settimeout(3)

    def tearDown(self):
        self.sock.close()

    def command(self, *args):
        self.sock.sendall(encode_command(*args))
        return self.read_response()

    def read_response(self):
        """Read one complete RESP response."""
        prefix = self.sock.recv(1)

        if prefix == b"+" or prefix == b"-" or prefix == b":":
            return prefix + self.read_line()

        if prefix == b"$":
            length = int(self.read_line())

            if length == -1:
                return b"$-1"

            data = self.read_exact(length)
            self.read_exact(2)  # Trailing CRLF
            return data

        raise ValueError(f"Unknown RESP response: {prefix}")

    def read_line(self):
        data = b""

        while not data.endswith(b"\r\n"):
            data += self.sock.recv(1)

        return data[:-2]

    def read_exact(self, length):
        data = b""

        while len(data) < length:
            chunk = self.sock.recv(length - len(data))

            if not chunk:
                raise ConnectionError("Connection closed")

            data += chunk

        return data

    # Basic commands

    def test_ping(self):
        self.assertEqual(self.command("PING"), b"+PONG")

    def test_set_get(self):
        self.assertEqual(self.command("SET", "test_key", "hello"), b"+OK")
        self.assertEqual(self.command("GET", "test_key"), b"hello")

    def test_missing_key(self):
        self.assertEqual(self.command("GET", "missing_key"), b"$-1")

    def test_del(self):
        self.command("SET", "delete_key", "value")
        self.assertEqual(self.command("DEL", "delete_key"), b":1")
        self.assertEqual(self.command("DEL", "delete_key"), b":0")

    def test_exists(self):
        self.command("SET", "exists_key", "value")
        self.assertEqual(self.command("EXISTS", "exists_key"), b":1")
        self.assertEqual(self.command("EXISTS", "missing"), b":0")

    # Integer operations

    def test_incr(self):
        self.assertEqual(self.command("INCR", "counter"), b":1")
        self.assertEqual(self.command("INCR", "counter"), b":2")

    def test_incr_invalid_value(self):
        self.command("SET", "not_integer", "hello")
        self.assertTrue(
            self.command("INCR", "not_integer").startswith(b"-ERR")
        )

    # TTL operations

    def test_expire_and_ttl(self):
        self.command("SET", "ttl_key", "value")

        self.assertEqual(self.command("EXPIRE", "ttl_key", "30"), b":1")

        ttl = int(self.command("TTL", "ttl_key")[1:])
        self.assertGreater(ttl, 0)
        self.assertLessEqual(ttl, 30)

    def test_persist(self):
        self.command("SET", "persist_key", "value")
        self.command("EXPIRE", "persist_key", "30")

        self.assertEqual(self.command("PERSIST", "persist_key"), b":1")
        self.assertEqual(self.command("TTL", "persist_key"), b":-1")

    def test_missing_ttl(self):
        self.assertEqual(self.command("TTL", "missing"), b":-2")

    # Argument validation

    def test_wrong_argument_count(self):
        response = self.command("SET", "only_one_argument")
        self.assertTrue(response.startswith(b"-ERR"))

    def test_unknown_command(self):
        response = self.command("UNKNOWN")
        self.assertTrue(response.startswith(b"-ERR"))

    def test_pipelining(self):
        commands = (
            encode_command("SET", "pipe_a", "10") +
            encode_command("SET", "pipe_b", "20") +
            encode_command("GET", "pipe_a") +
            encode_command("GET", "pipe_b")
        )

        self.sock.sendall(commands)

        responses = [
            self.read_response(),
            self.read_response(),
            self.read_response(),
            self.read_response()
        ]

        self.assertEqual(
            responses,
            [b"+OK", b"+OK", b"10", b"20"]
        )

    def test_malformed_resp(self):
        malformed_commands = [
            b"PING\r\n",          # Not a RESP array
            b"*0\r\n",            # Empty array
            b"*-1\r\n",           # Negative array length
            b"*1\r\n$-1\r\n",      # Negative bulk string length
            b"*1\r\n$3\r\nabcXX"  # Missing valid CRLF
        ]

        for command in malformed_commands:
            with self.subTest(command=command):
                self.sock.sendall(command)

                response = self.sock.recv(1024)

                self.assertTrue(
                    response.startswith(b"-ERR Protocol error\r\n")
                )

                # The server closes the connection after a protocol error.
                self.sock.close()

                # Create a fresh connection for the next test case.
                self.sock = socket.create_connection((HOST, PORT))
                self.sock.settimeout(3)

    
    def test_persistence(self):
        # Store keys with and without TTL.
        self.assertEqual(
            self.command("SET", "persist_name", "ishan"),
            b"+OK"
        )

        self.assertEqual(
            self.command("SET", "persist_session", "active"),
            b"+OK"
        )

        self.assertEqual(
            self.command("EXPIRE", "persist_session", "60"),
            b":1"
        )

        # Close this client before shutting down the server.
        self.sock.close()

        # Stop the server. SIGTERM triggers snapshot saving.
        self.server.terminate()
        self.server.wait(timeout=5)

        self.assertTrue(os.path.exists("dump.rdb"))

        # Start a fresh server. It should load dump.rdb.
        self.__class__.server = subprocess.Popen(
            [SERVER],
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL
        )

        # Wait for the restarted server.
        for _ in range(50):
            try:
                self.sock = socket.create_connection(
                    (HOST, PORT),
                    timeout=1
                )
                self.sock.settimeout(3)
                break
            except OSError:
                time.sleep(0.1)
        else:
            self.fail("MiniRedis failed to restart")

        # Verify recovered values.
        self.assertEqual(
            self.command("GET", "persist_name"),
            b"ishan"
        )

        self.assertEqual(
            self.command("GET", "persist_session"),
            b"active"
        )

        # Verify that the original TTL was preserved.
        ttl = int(self.command("TTL", "persist_session")[1:])

        self.assertGreater(ttl, 0)
        self.assertLessEqual(ttl, 60)


if __name__ == "__main__":
    unittest.main(verbosity=2)
