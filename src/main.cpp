
#include <iostream>
#include "store.hpp"

int main() {
    Store db;

    db.set("name", "Ishan");
    db.set("language", "C++");

    std::string value;

    if (db.get("name", value)) {
        std::cout << value << '\n';
    }

    std::cout << db.exists("language") << '\n';

    db.del("language");

    std::cout << db.exists("language") << '\n';
    std::cout << db.size() << '\n';

    return 0;
}
