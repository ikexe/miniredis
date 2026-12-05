
import socket
import threading
import time

HOST = "127.0.0.1"
PORT = 6379

NUM_CLIENTS = 20
KEYS_PER_CLIENT = 500


def encode_command(*args):
    result = f"*{len(args)}\r\n"

    for arg in args:
        encoded = str(arg).encode()
        result += f"${len(encoded)}\r\n"
        result += encoded.decode() + "\r\n"

    return result.encode()


def read_response(sock):
    prefix = sock.recv(1)

    if prefix in (b"+", b"-", b":"):
        data = b""

        while not data.endswith(b"\r\n"):
            data += sock.recv(1)

        return prefix + data[:-2]

    if prefix == b"$":
        length = int(read_line(sock))

        if length == -1:
            return b"$-1"

        data = read_exact(sock, length)
        read_exact(sock, 2)
        return data

    raise ValueError("Invalid response")


def read_line(sock):
    data = b""

    while not data.endswith(b"\r\n"):
        data += sock.recv(1)

    return data[:-2]


def read_exact(sock, length):
    data = b""

    while len(data) < length:
        chunk = sock.recv(length - len(data))

        if not chunk:
            raise ConnectionError("Connection closed")

        data += chunk

    return data


def client_worker(client_id, errors):
    try:
        with socket.create_connection((HOST, PORT)) as sock:
            sock.settimeout(10)

            # Write 500 keys.
            for i in range(KEYS_PER_CLIENT):
                key = f"client_{client_id}_key_{i}"
                value = f"value_{i}"

                sock.sendall(encode_command("SET", key, value))

                response = read_response(sock)

                if response != b"+OK":
                    raise RuntimeError(f"SET failed: {key}")

            # Read back all 500 keys.
            for i in range(KEYS_PER_CLIENT):
                key = f"client_{client_id}_key_{i}"
                expected = f"value_{i}".encode()

                sock.sendall(encode_command("GET", key))

                response = read_response(sock)

                if response != expected:
                    raise RuntimeError(f"GET failed: {key}")

    except Exception as error:
        errors.append((client_id, str(error)))


def main():
    errors = []
    threads = []

    start = time.perf_counter()

    for client_id in range(NUM_CLIENTS):
        thread = threading.Thread(
            target=client_worker,
            args=(client_id, errors)
        )

        threads.append(thread)
        thread.start()

    for thread in threads:
        thread.join()

    elapsed = time.perf_counter() - start

    total_operations = (
        NUM_CLIENTS * KEYS_PER_CLIENT * 2
    )

    print(f"Clients: {NUM_CLIENTS}")
    print(f"Keys per client: {KEYS_PER_CLIENT}")
    print(f"Total operations: {total_operations}")
    print(f"Time: {elapsed:.3f} seconds")
    print(f"Throughput: {total_operations / elapsed:.2f} ops/sec")

    if errors:
        print(f"Errors: {len(errors)}")

        for error in errors:
            print(error)

    else:
        print("All stress tests passed!")


if __name__ == "__main__":
    main()
