#include "command.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>

using namespace std;

CommandResult processCommand(
    Store& db,
    const vector<string>& args
) {
    if (args.empty()) {
        return {ResponseType::ERROR, "ERR empty command"};
    }

    string command = args[0];

    transform(
        command.begin(),
        command.end(),
        command.begin(),
        [](unsigned char c) {
            return static_cast<char>(toupper(c));
        }
    );

    if (command == "SET") {
        if (args.size() != 3) {
            return {ResponseType::ERROR, "ERR wrong number of arguments"};
        }

        db.set(args[1], args[2]);
        return {ResponseType::SIMPLE_STRING, "OK"};
    }
    else if (command == "GET") {
        if (args.size() != 2) {
            return {ResponseType::ERROR, "ERR wrong number of arguments"};
        }

        string value;

        if (db.get(args[1], value)) {
            return {ResponseType::BULK_STRING, value};
        }

        return {ResponseType::NULL_BULK_STRING, ""};
    }
    else if (command == "DEL") {
        if (args.size() != 2) {
            return {ResponseType::ERROR, "ERR wrong number of arguments"};
        }

        return {
            ResponseType::INTEGER,
            to_string(db.del(args[1]))
        };
    }
    else if (command == "EXISTS") {
        if (args.size() != 2) {
            return {ResponseType::ERROR, "ERR wrong number of arguments"};
        }

        return {
            ResponseType::INTEGER,
            to_string(db.exists(args[1]))
        };
    }
    else if (command == "INCR") {
        if (args.size() != 2) {
            return {ResponseType::ERROR, "ERR wrong number of arguments"};
        }

        long long new_value;

        IncrStatus status = db.incr(args[1], new_value);

        if (status == IncrStatus::SUCCESS) {
            return {
                ResponseType::INTEGER,
                std::to_string(new_value)
            };
        }

        return {
            ResponseType::ERROR,
            "ERR value is not an integer or out of range"
        };
    }
    else if (command == "EXPIRE") {
        if (args.size() != 3) {
            return {ResponseType::ERROR, "ERR wrong number of arguments"};
        }

        long long seconds;

        auto result = std::from_chars(
            args[2].data(),
            args[2].data() + args[2].size(),
            seconds
        );

        if (result.ec != std::errc{} ||
            result.ptr != args[2].data() + args[2].size()) {
            return {ResponseType::ERROR, "ERR invalid integer"};
        }

        return {
            ResponseType::INTEGER,
            std::to_string(db.expire(args[1], seconds))
        };
    }
    else if (command == "TTL") {
        if (args.size() != 2) {
            return {ResponseType::ERROR, "ERR wrong number of arguments"};
        }

        return {
            ResponseType::INTEGER,
            std::to_string(db.ttl(args[1]))
        };
    }
    else if (command == "PERSIST") {
        if (args.size() != 2) {
            return {ResponseType::ERROR, "ERR wrong number of arguments"};
        }

        return {
            ResponseType::INTEGER,
            std::to_string(db.persist(args[1]))
        };
    }
    else if (command == "SIZE") {
        if (args.size() != 1) {
            return {ResponseType::ERROR, "ERR wrong number of arguments"};
        }

        return {
            ResponseType::INTEGER,
            to_string(db.size())
        };
    }
    else if (command == "PING") {
        if (args.size() != 1) {
            return {ResponseType::ERROR, "ERR wrong number of arguments"};
        }

        return {ResponseType::SIMPLE_STRING, "PONG"};
    }

    return {ResponseType::ERROR, "ERR unknown command"};
}