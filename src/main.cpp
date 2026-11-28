#include "store.hpp"
#include "server.hpp"

int main() {
    Store db;

    return runServer(db);
}