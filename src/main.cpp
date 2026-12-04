#include "store.hpp"
#include "server.hpp"

#include <iostream>

int main() {
    Store db;

    // Recover the database before starting the server.
    if (!db.loadSnapshot("dump.rdb")) {
        std::cerr << "Failed to load snapshot\n";
        return 1;
    }

    std::cout << "Database loaded successfully\n";

    return runServer(db);
}