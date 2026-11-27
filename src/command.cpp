
#include "command.hpp"

#include <sstream>
#include <vector>
#include <algorithm>
#include <cctype>

using namespace std;

// Convert input into individual tokens.
vector<string> tokenize(const string& input) {
    istringstream stream(input);

    vector<string> tokens;
    string token;

    while (stream >> token) {
        tokens.push_back(token);
    }

    return tokens;
}

// Execute a command using the storage engine.
string processCommand(Store& db, const string& input) {
    vector<string> tokens = tokenize(input);

    if (tokens.empty()) {
        return "";
    }

    // Make the command case-insensitive.
    string command = tokens[0];

    transform(command.begin(), command.end(),
              command.begin(),
              [](unsigned char c) {
                  return static_cast<char>(toupper(c));
              });

    // SET key value
    if (command == "SET") {
        if (tokens.size() != 3) {
            return "ERR wrong number of arguments";
        }

        db.set(tokens[1], tokens[2]);
        return "OK";
    }

    // GET key
    else if (command == "GET") {
        if (tokens.size() != 2) {
            return "ERR wrong number of arguments";
        }

        string value;

        if (db.get(tokens[1], value)) {
            return value;
        }

        return "(nil)";
    }

    // DEL key
    else if (command == "DEL") {
        if (tokens.size() != 2) {
            return "ERR wrong number of arguments";
        }

        return "(integer) " + to_string(db.del(tokens[1]));
    }

    // EXISTS key
    else if (command == "EXISTS") {
        if (tokens.size() != 2) {
            return "ERR wrong number of arguments";
        }

        return "(integer) " + to_string(db.exists(tokens[1]));
    }

    // SIZE
    else if (command == "SIZE") {
        if (tokens.size() != 1) {
            return "ERR wrong number of arguments";
        }

        return "(integer) " + to_string(db.size());
    }

    // PING
    else if (command == "PING") {
        if (tokens.size() != 1) {
            return "ERR wrong number of arguments";
        }

        return "PONG";
    }

    return "ERR unknown command";
}
