
#include "command.hpp"

#include <algorithm>
#include <cctype>

using namespace std;

// Execute a command using the storage engine.
string processCommand(Store& db, const vector<string>& args) {

    if (args.empty()) {
        return "";
    }

    // Make the command case-insensitive.
    string command = args[0];

    transform(command.begin(), command.end(),
              command.begin(),
              [](unsigned char c) {
                  return static_cast<char>(toupper(c));
              });

    // SET key value
    if (command == "SET") {
        if (args.size() != 3) {
            return "ERR wrong number of arguments";
        }

        db.set(args[1], args[2]);
        return "OK";
    }

    // GET key
    else if (command == "GET") {
        if (args.size() != 2) {
            return "ERR wrong number of arguments";
        }

        string value;

        if (db.get(args[1], value)) {
            return value;
        }

        return "(nil)";
    }

    // DEL key
    else if (command == "DEL") {
        if (args.size() != 2) {
            return "ERR wrong number of arguments";
        }

        return "(integer) " + to_string(db.del(args[1]));
    }

    // EXISTS key
    else if (command == "EXISTS") {
        if (args.size() != 2) {
            return "ERR wrong number of arguments";
        }

        return "(integer) " + to_string(db.exists(args[1]));
    }

    // SIZE
    else if (command == "SIZE") {
        if (args.size() != 1) {
            return "ERR wrong number of arguments";
        }

        return "(integer) " + to_string(db.size());
    }

    // PING
    else if (command == "PING") {
        if (args.size() != 1) {
            return "ERR wrong number of arguments";
        }

        return "PONG";
    }

    return "ERR unknown command";
}
