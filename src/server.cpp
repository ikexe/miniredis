
#include "server.hpp"
#include "command.hpp"
#include "resp.hpp"

#include <iostream>
#include <string>
#include <vector>
#include <cstring>
#include <cerrno>

#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>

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
            if (errno == EINTR) {
                continue;
            }
            return false;
        }

        if (n == 0) {
            return false;
        }

        sent += static_cast<size_t>(n);
    }

    return true;
}

int runServer(Store& db) {

    // 1. Create socket
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (server_fd < 0) {
        std::cerr << "Socket creation failed\n";
        return 1;
    }

    // Allow quick reuse of the port
    int opt = 1;

    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR,
                   &opt, sizeof(opt)) < 0) {
        std::cerr << "setsockopt failed\n";
        close(server_fd);
        return 1;
    }

    // 2. Configure server address
    sockaddr_in address{};

    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(6379);

    // 3. Bind socket
    if (bind(server_fd, (sockaddr*)&address,
             sizeof(address)) < 0) {
        std::cerr << "Bind failed: " << strerror(errno) << '\n';
        close(server_fd);
        return 1;
    }

    // 4. Start listening
    if (listen(server_fd, 5) < 0) {
        std::cerr << "Listen failed\n";
        close(server_fd);
        return 1;
    }

    std::cout << "MiniRedis TCP Server\n";
    std::cout << "Listening on port 6379...\n";

    // 5. Accept clients
    while (true) {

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

            std::cerr << "Accept failed\n";
            continue;
        }

        std::cout << "Client connected\n";

        char buffer[1024];
        std::string pending;
        bool client_alive = true;

        // 6. Receive commands from client
        while (client_alive) {

            ssize_t bytes_received = recv(
                client_fd,
                buffer,
                sizeof(buffer),
                0
            );

            if (bytes_received <= 0) {
                break;
            }

            pending.append(buffer,
                           static_cast<size_t>(bytes_received));

            // Process every complete RESP command
            while (!pending.empty()) {

                std::vector<std::string> args;
                size_t bytes_consumed = 0;

                ParseStatus status = parseRESPCommand(
                    pending,
                    args,
                    bytes_consumed
                );

                // We need more data before we can process this command.
                if (status == ParseStatus::INCOMPLETE) {
                    break;
                }

                // The client sent invalid RESP data.
                if (status == ParseStatus::ERROR) {
                    sendAll(client_fd, "-ERR Protocol error\r\n");
                    client_alive = false;
                    break;
                }

                // Remove the command we have just parsed.
                pending.erase(0, bytes_consumed);

                // Execute the command.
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


            // Stop receiving if sending a response failed
            if (!client_alive) {
                break;
            }

        }

        close(client_fd);
        std::cout << "Client disconnected\n";
    }

    close(server_fd);
    return 0;
}
