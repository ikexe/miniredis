# MiniRedis

A lightweight, Redis-inspired in-memory key-value database written in C++.

MiniRedis implements a TCP server, RESP2 communication, concurrent client handling, key expiration and snapshot-based persistence. It supports a subset of common Redis commands.

The project was built to explore database internals, network programming, concurrency, protocol parsing and storage management in C++.

## Features

- **In-memory storage** using a hash table (`std::unordered_map`).
- **Redis-like commands** for key-value operations.
- **TTL support** for automatic key expiration.
- **Thread-safe storage** using `std::mutex`.
- **TCP server** supporting multiple concurrent clients.
- **RESP2 protocol** for client-server communication.
- **Command pipelining** to process multiple requests from one connection.
- **Snapshot persistence** to save and restore database state.
- **Graceful shutdown** with snapshot saving.
- **Automated tests** using Python's `unittest`.

## Supported Commands

| Command              | Description                         |
| -------------------- | ----------------------------------- |
| `PING`               | Check whether the server is running |
| `SET key value`      | Store a key-value pair              |
| `GET key`            | Retrieve a value                    |
| `DEL key`            | Delete a key                        |
| `EXISTS key`         | Check whether a key exists          |
| `INCR key`           | Increment an integer value          |
| `EXPIRE key seconds` | Set a key's expiration time         |
| `TTL key`            | Get the remaining time to live      |
| `PERSIST key`        | Remove a key's expiration           |
| `SIZE`               | Return the number of active keys    |

Command names are case-insensitive.

## Project Structure

```text
miniredis/
├── CMakeLists.txt
├── README.md
├── .gitignore
│
├── include/
│   ├── store.hpp
│   ├── command.hpp
│   ├── server.hpp
│   └── resp.hpp
│
├── src/
│   ├── main.cpp
│   ├── store.cpp
│   ├── command.cpp
│   ├── server.cpp
│   └── resp.cpp
│
├── tests/
│   ├── test_miniredis.py
│   └── stress_test.py
│
└── build/
```

## Requirements

- C++17-compatible compiler
- CMake
- Linux or another POSIX-compatible environment
- Python 3 for automated tests
- `redis-cli` is optional for manual testing

## Build and Run

Clone the repository:

```bash
git clone https://github.com/ikexe/miniredis.git
cd miniredis
```

Create the build directory and compile:

```bash
cmake -S . -B build
cmake --build build
```

Start the server:

```bash
./build/miniredis
```

The server listens on:

```text
127.0.0.1:6379
```

## Usage

You can connect using `redis-cli`:

```bash
redis-cli -p 6379
```

Example commands:

```text
127.0.0.1:6379> PING
PONG

127.0.0.1:6379> SET name ishan
OK

127.0.0.1:6379> GET name
"ishan"

127.0.0.1:6379> EXISTS name
(integer) 1

127.0.0.1:6379> INCR counter
(integer) 1

127.0.0.1:6379> EXPIRE name 60
(integer) 1

127.0.0.1:6379> TTL name
(integer) 59

127.0.0.1:6379> PERSIST name
(integer) 1
```

## Architecture

### 1. Storage Engine

The storage engine uses `std::unordered_map` to store key-value pairs.

Each entry contains:

- A string value.
- An optional expiration timestamp.

A mutex protects the shared hash table from concurrent access by client threads.

Expired keys are removed lazily when relevant operations access them.

### 2. Command Processing

Commands are parsed into a vector of strings and passed to the command processor.

The command processor:

1. Validates the command and its arguments.
2. Executes the corresponding storage operation.
3. Returns a structured response.

### 3. RESP2 Protocol

MiniRedis supports RESP2 arrays of bulk strings for incoming commands.

The parser handles incomplete requests and supports buffered input. It also applies limits to array sizes and bulk-string lengths.

Responses use Redis-compatible RESP2 types, including simple strings, errors, integers, bulk strings and null bulk strings.

### 4. TCP Server

The server uses POSIX sockets and a thread-per-client model.

Each client connection is handled by a separate thread. Multiple commands can be sent through one connection, including pipelined requests.

### 5. Persistence

MiniRedis saves database snapshots to `dump.rdb` during graceful shutdown.

Snapshots include:

- Keys and values.
- Expiration timestamps.
- Database metadata.

The server loads the snapshot during startup and restores the database state.

**Note:** The snapshot uses a custom binary format. It is not compatible with Redis RDB files, despite using the `dump.rdb` filename.

## Testing

Run the automated test suite:

```bash
python -m unittest discover -s tests -p "test_miniredis.py" -v
```

The test suite covers:

- Basic commands.
- Integer operations.
- TTL and expiration.
- Argument validation.
- Pipelining.
- Malformed RESP requests.
- Persistence and recovery after restart.

Run the concurrent stress test separately.

First, start MiniRedis:

```bash
./build/miniredis
```

Then, in another terminal:

```bash
python tests/stress_test.py
```

The stress test runs 20 concurrent clients, each performing 500 SET operations followed by 500 GET operations.

## Benchmarking

MiniRedis was benchmarked against Redis using `redis-benchmark`.

Test configuration:

- 100,000 requests per operation.
- 20 concurrent clients.
- 3-byte payloads.
- SET and GET operations.

One recorded run produced:

| Metric              |     MiniRedis |         Redis |
| ------------------- | ------------: | ------------: |
| SET throughput      | 132,275 req/s | 144,928 req/s |
| GET throughput      | 137,741 req/s | 148,588 req/s |
| SET average latency |      0.066 ms |      0.078 ms |
| GET average latency |      0.056 ms |      0.074 ms |

These are preliminary results from a single run, not a comprehensive performance evaluation. Results can vary with system load and hardware.

## Current Limitations

- Supports a subset of Redis commands.
- Supports RESP2 arrays of bulk strings, not the full RESP2 specification.
- No Redis RDB compatibility.
- No replication or clustering.
- No authentication or access control.
- No configurable memory limit or LRU eviction yet.
- Uses a thread-per-client server model.

## Planned Improvements

- [ ] LRU eviction.
- [ ] Configurable memory limits.
- [ ] More comprehensive benchmarking.
- [ ] Improved connection and thread management.
- [ ] Additional automated tests.
- [ ] Performance optimizations.

## Learning Goals

This project explores practical concepts in:

- C++ and object-oriented design.
- Hash-table-based storage.
- Memory management and eviction policies.
- TCP socket programming.
- Multithreading and synchronization.
- Network protocol design.
- Binary serialization and persistence.
- Automated testing and benchmarking.
