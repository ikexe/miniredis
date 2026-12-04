
#include "server.hpp"
#include "command.hpp"
#include "resp.hpp"

#include <atomic>
#include <cerrno>
#include <csignal>
#include <cstring>
#include <functional>
#include <iostream>
#include <string>
#include <vector>

#include <sys/socket.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <thread>
#include <unistd.h>

// Shared shutdown flag.
// Lock-free atomic operations are safe to use in a signal handler.
static std::atomic<bool> shutdown_requested{false};

void handleSignal(int signal_number) {
    (void)signal_number;
    shutdown_requested.store(true, std::memory_order_relaxed);
}

bool sendAll(int client_fd, const std::string& message) {
    size_t sent = 0;

    while (sent < message.size()) {
        ssize_t n = send(
            client_fd,
            message.data() + sent,
            message.size() - sent,
            MSG_NOSIGNAL
        );

        if (n < 0) {
            if (errno == EINTR) continue;
            return false;
        }

        if (n == 0) return false;

        sent += static_cast<size_t>(n);
    }

    return true;
}

void handleClient(Store& db, int client_fd) {
    std::cout << "Client connected\n";

    char buffer[1024];
    std::string pending;
    bool client_alive = true;

    while (client_alive &&
           !shutdown_requested.load(std::memory_order_relaxed)) {

        ssize_t bytes_received = recv(
            client_fd,
            buffer,
            sizeof(buffer),
            0
        );

        if (bytes_received < 0) {
            if (errno == EINTR) continue;

            // Timeout: check whether shutdown was requested.
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                continue;
            }

            break;
        }

        if (bytes_received == 0) break;

        pending.append(
            buffer,
            static_cast<size_t>(bytes_received)
        );

        while (!pending.empty() &&
               !shutdown_requested.load(std::memory_order_relaxed)) {

            std::vector<std::string> args;
            size_t bytes_consumed = 0;

            ParseStatus status = parseRESPCommand(
                pending,
                args,
                bytes_consumed
            );

            if (status == ParseStatus::INCOMPLETE) {
                break;
            }

            if (status == ParseStatus::ERROR) {
                sendAll(client_fd, "-ERR Protocol error\r\n");
                client_alive = false;
                break;
            }

            pending.erase(0, bytes_consumed);

            CommandResult result = processCommand(db, args);

            std::string encoded_response;

            switch (result.type) {
                case ResponseType::SIMPLE_STRING:
                    encoded_response = "+" + result.value + "\r\n";
                    break;

                case ResponseType::ERROR:
                    encoded_response = "-" + result.value + "\r\n";
                    break;

                case ResponseType::INTEGER:
                    encoded_response = ":" + result.value + "\r\n";
                    break;

                case ResponseType::BULK_STRING:
                    encoded_response =
                        "$" + std::to_string(result.value.size()) +
                        "\r\n" + result.value + "\r\n";
                    break;

                case ResponseType::NULL_BULK_STRING:
                    encoded_response = "$-1\r\n";
                    break;
            }

            if (!sendAll(client_fd, encoded_response)) {
                client_alive = false;
                break;
            }
        }
    }

    close(client_fd);
    std::cout << "Client disconnected\n";
}

int runServer(Store& db) {
    shutdown_requested.store(false, std::memory_order_relaxed);

    // Register signal handlers.
    struct sigaction action{};
    action.sa_handler = handleSignal;
    sigemptyset(&action.sa_mask);
    action.sa_flags = 0;

    if (sigaction(SIGINT, &action, nullptr) < 0 ||
        sigaction(SIGTERM, &action, nullptr) < 0) {
        std::cerr << "Signal handler setup failed\n";
        return 1;
    }

    // 1. Create socket.
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (server_fd < 0) {
        std::cerr << "Socket creation failed\n";
        return 1;
    }

    // 2. Allow quick reuse of the port.
    int opt = 1;

    if (setsockopt(
            server_fd,
            SOL_SOCKET,
            SO_REUSEADDR,
            &opt,
            sizeof(opt)
        ) < 0) {
        std::cerr << "setsockopt failed\n";
        close(server_fd);
        return 1;
    }

    // 3. Configure server address.
    sockaddr_in address{};

    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(6379);

    // 4. Bind socket.
    if (bind(
            server_fd,
            (sockaddr*)&address,
            sizeof(address)
        ) < 0) {
        std::cerr << "Bind failed: " << strerror(errno) << '\n';
        close(server_fd);
        return 1;
    }

    // 5. Start listening.
    if (listen(server_fd, 5) < 0) {
        std::cerr << "Listen failed\n";
        close(server_fd);
        return 1;
    }

    std::cout << "MiniRedis TCP Server\n";
    std::cout << "Listening on port 6379...\n";

    std::vector<std::thread> client_threads;

    // 6. Accept clients.
    while (!shutdown_requested.load(std::memory_order_relaxed)) {
        sockaddr_in client_address{};
        socklen_t client_length = sizeof(client_address);

        int client_fd = accept(
            server_fd,
            (sockaddr*)&client_address,
            &client_length
        );

        if (client_fd < 0) {
            if (errno == EINTR) {
                continue;
            }

            if (shutdown_requested.load(std::memory_order_relaxed)) {
                break;
            }

            std::cerr << "Accept failed: " << strerror(errno) << '\n';
            break;
        }

        // Give idle clients a one-second receive timeout.
        timeval timeout{};
        timeout.tv_sec = 1;
        timeout.tv_usec = 0;

        if (setsockopt(
                client_fd,
                SOL_SOCKET,
                SO_RCVTIMEO,
                &timeout,
                sizeof(timeout)
            ) < 0) {
            std::cerr << "Could not set client timeout\n";
            close(client_fd);
            continue;
        }

        client_threads.emplace_back(
            handleClient,
            std::ref(db),
            client_fd
        );
    }

    std::cout << "\nShutting down server...\n";

    // 7. Stop accepting new connections.
    close(server_fd);

    // 8. Wait for all client threads to finish.
    for (std::thread& client_thread : client_threads) {
        if (client_thread.joinable()) {
            client_thread.join();
        }
    }

    std::cout << "All client threads stopped\n";

    // 9. Save the database.
    if (!db.saveSnapshot("dump.rdb")) {
        std::cerr << "Snapshot save failed\n";
        return 1;
    }

    std::cout << "Snapshot saved successfully\n";
    std::cout << "Server stopped\n";

    return 0;
}
