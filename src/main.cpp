
#include <iostream>
#include <string>

#include "store.hpp"
#include "command.hpp"

int main() {
    Store db;

    std::string input;

    std::cout << "MiniRedis CLI\n";

    while (true) {
        std::cout << "miniredis> ";

        if (!std::getline(std::cin, input)) {
            break;
        }

        std::string response = processCommand(db, input);

        if (!response.empty()) {
            std::cout << response << '\n';
        }
    }

    return 0;
}
