#ifndef COMMAND_HPP
#define COMMAND_HPP

#include <string>
#include <vector>
#include "store.hpp"

enum class ResponseType {
    SIMPLE_STRING,
    ERROR,
    INTEGER,
    BULK_STRING,
    NULL_BULK_STRING
};

struct CommandResult {
    ResponseType type;
    std::string value;
};

CommandResult processCommand(
    Store& db,
    const std::vector<std::string>& args
);

#endif