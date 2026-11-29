#ifndef RESP_HPP
#define RESP_HPP

#include <string>
#include <vector>

enum class ParseStatus {
    INCOMPLETE,
    COMPLETE,
    ERROR
};

ParseStatus parseRESPCommand(
    const std::string& input,
    std::vector<std::string>& args,
    size_t& bytes_consumed
);

#endif