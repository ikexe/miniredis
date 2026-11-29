#include "resp.hpp"

#include <charconv>
#include <string_view>

static bool parseInteger(
    std::string_view text,
    long long& value
) {
    auto result = std::from_chars(
        text.data(),
        text.data() + text.size(),
        value
    );

    return result.ec == std::errc() &&
           result.ptr == text.data() + text.size();
}


ParseStatus parseRESPCommand(
    const std::string& input,
    std::vector<std::string>& args,
    size_t& bytes_consumed
) {
    args.clear();
    bytes_consumed = 0;

    if (input.empty()) {
        return ParseStatus::INCOMPLETE;
    }

    // Step 1: Check for an array
    if (input[0] != '*') {
        return ParseStatus::ERROR;
    }

    // Step 2: Find the end of the array header
    size_t pos = input.find("\r\n");

    if (pos == std::string::npos) {
        return ParseStatus::INCOMPLETE;
    }

    // Step 3: Read the number of array elements
    long long count;

    if (!parseInteger(
            std::string_view(input).substr(1, pos - 1),
            count
        ) || count <= 0 || count > 1024) {
        return ParseStatus::ERROR;
    }

    pos += 2;

    // Step 4: Read every bulk string
    for (long long i = 0; i < count; i++) {

        if (pos >= input.size()) {
            return ParseStatus::INCOMPLETE;
        }

        if (input[pos] != '$') {
            return ParseStatus::ERROR;
        }

        // Find the end of the bulk string length
        size_t end = input.find("\r\n", pos);

        if (end == std::string::npos) {
            return ParseStatus::INCOMPLETE;
        }

        // Read the length
        long long length;

        if (!parseInteger(
                std::string_view(input).substr(
                    pos + 1,
                    end - pos - 1
                ),
                length
            ) || length < 0 || length > 1024 * 1024) {
            return ParseStatus::ERROR;
        }

        // Move past the length header
        pos = end + 2;

        // Check whether the complete string has arrived
        if (input.size() - pos < static_cast<size_t>(length) + 2) {
            return ParseStatus::INCOMPLETE;
        }

        // Check the ending CRLF
        if (input[pos + length] != '\r' ||
            input[pos + length + 1] != '\n') {
            return ParseStatus::ERROR;
        }

        // Extract the actual string
        args.push_back(
            input.substr(pos, static_cast<size_t>(length))
        );

        // Move to the next element
        pos += static_cast<size_t>(length) + 2;
    }

    // Step 5: Return the number of bytes consumed
    bytes_consumed = pos;

    return ParseStatus::COMPLETE;
}