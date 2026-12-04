#include "store.hpp"
#include <charconv>
#include <limits>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <fstream> 
#include <unordered_map>
#include <utility>


namespace {
    constexpr char MAGIC[8] = {'M', 'R', 'D', 'B', '0', '0', '0', '1'};
    constexpr uint32_t VERSION = 1;

    constexpr uint64_t MAX_ENTRIES = 1'000'000;
    constexpr uint64_t MAX_FIELD_SIZE = 64ULL * 1024 * 1024;

    template <typename T>
    bool writeNumber(std::ofstream& out, T value) {
        out.write(
            reinterpret_cast<const char*>(&value),
            sizeof(T)
        );

        return static_cast<bool>(out);
    }

    template <typename T>
    bool readNumber(std::ifstream& in, T& value) {
        in.read(
            reinterpret_cast<char*>(&value),
            sizeof(T)
        );

        return static_cast<bool>(in);
    }

    bool writeString(std::ofstream& out, const std::string& value) {
        uint64_t length = value.size();

        if (!writeNumber(out, length)) {
            return false;
        }

        out.write(value.data(), static_cast<std::streamsize>(length));

        return static_cast<bool>(out);
    }

    bool readString(std::ifstream& in, std::string& value) {
        uint64_t length;

        if (!readNumber(in, length) || length > MAX_FIELD_SIZE) {
            return false;
        }

        value.resize(static_cast<size_t>(length));

        in.read(value.data(), static_cast<std::streamsize>(length));

        return static_cast<bool>(in);
    }
}

bool Store::isExpired(const Entry& entry) const {
    if (!entry.expires_at.has_value()) {
        return false;
    }

    return std::chrono::system_clock::now() >= *entry.expires_at;
}

bool Store::removeIfExpired(const std::string& key) {
    auto it = data.find(key);

    if (it == data.end()) {
        return false;
    }

    if (isExpired(it->second)) {
        data.erase(it);
        return true;
    }

    return false;
}

void Store::set(const std::string& key, const std::string& value) {
    std::lock_guard<std::mutex> lock(mtx);

    // Replacing a key clears its previous TTL.
    data[key] = Entry{value, std::nullopt};
}

bool Store::get(const std::string& key, std::string& value) {
    std::lock_guard<std::mutex> lock(mtx);

    if (removeIfExpired(key)) {
        return false;
    }

    auto it = data.find(key);

    if (it == data.end()) {
        return false;
    }

    value = it->second.value;
    return true;
}

bool Store::del(const std::string& key) {
    std::lock_guard<std::mutex> lock(mtx);

    removeIfExpired(key);

    return data.erase(key) > 0;
}

bool Store::exists(const std::string& key) {
    std::lock_guard<std::mutex> lock(mtx);

    if (removeIfExpired(key)) {
        return false;
    }

    return data.find(key) != data.end();
}

int Store::size() const {
    std::lock_guard<std::mutex> lock(mtx);

    int count = 0;

    for (const auto& [key, entry] : data) {
        if (!isExpired(entry)) {
            count++;
        }
    }

    return count;
}

IncrStatus Store::incr(const std::string& key, long long& new_value) {
    std::lock_guard<std::mutex> lock(mtx);

    removeIfExpired(key);

    auto it = data.find(key);

    if (it == data.end()) {
        new_value = 1;
        data[key] = Entry{"1", std::nullopt};
        return IncrStatus::SUCCESS;
    }

    long long current_value;

    const std::string& stored_value = it->second.value;

    auto result = std::from_chars(
        stored_value.data(),
        stored_value.data() + stored_value.size(),
        current_value
    );

    if (result.ec == std::errc::result_out_of_range) {
        return IncrStatus::OVERFLOW;
    }

    if (result.ec != std::errc{} ||
        result.ptr != stored_value.data() + stored_value.size()) {
        return IncrStatus::NOT_INTEGER;
    }

    if (current_value == std::numeric_limits<long long>::max()) {
        return IncrStatus::OVERFLOW;
    }

    new_value = current_value + 1;
    it->second.value = std::to_string(new_value);

    return IncrStatus::SUCCESS;
}

bool Store::expire(const std::string& key, long long seconds) {
    std::lock_guard<std::mutex> lock(mtx);

    if (removeIfExpired(key)) {
        return false;
    }

    auto it = data.find(key);

    if (it == data.end()) {
        return false;
    }

    if (seconds <= 0) {
        data.erase(it);
        return true;
    }

    auto now = std::chrono::system_clock::now();
    auto max_time = std::chrono::system_clock::time_point::max();

    auto remaining = max_time - now;

    if (std::chrono::seconds(seconds) > remaining) {
        it->second.expires_at = max_time;
    } else {
        it->second.expires_at = now + std::chrono::seconds(seconds);
    }

    return true;
}

long long Store::ttl(const std::string& key) {
    std::lock_guard<std::mutex> lock(mtx);

    if (removeIfExpired(key)) {
        return -2;
    }

    auto it = data.find(key);

    if (it == data.end()) {
        return -2;
    }

    if (!it->second.expires_at.has_value()) {
        return -1;
    }

    auto remaining = *it->second.expires_at -
                     std::chrono::system_clock::now();

    return std::chrono::duration_cast<std::chrono::seconds>(
        remaining
    ).count();
}

bool Store::persist(const std::string& key) {
    std::lock_guard<std::mutex> lock(mtx);

    if (removeIfExpired(key)) {
        return false;
    }

    auto it = data.find(key);

    if (it == data.end()) {
        return false;
    }

    if (!it->second.expires_at.has_value()) {
        return false;
    }

    it->second.expires_at.reset();
    return true;
}


bool Store::saveSnapshot(const std::string& filename) {
    std::lock_guard<std::mutex> lock(mtx);

    std::string temp_filename = filename + ".tmp";

    std::ofstream out(temp_filename, std::ios::binary | std::ios::trunc);

    if (!out) {
        return false;
    }

    // Count only keys that have not expired.
    uint64_t count = 0;


    for (const auto& [key, entry] : data) {
        if (!isExpired(entry)) {
            count++;
        }
    }

    out.write(MAGIC, sizeof(MAGIC));

    if (!out || !writeNumber(out, VERSION) ||
        !writeNumber(out, count)) {
        out.close();
        std::remove(temp_filename.c_str());
        return false;
    }

    for (const auto& [key, entry] : data) {
        if (isExpired(entry)) {
            continue;
        }

        int64_t expiry = -1;

        if (entry.expires_at.has_value()) {
            auto milliseconds =
                std::chrono::duration_cast<std::chrono::milliseconds>(
                    entry.expires_at->time_since_epoch()
                ).count();

            expiry = milliseconds;
        }

        if (!writeString(out, key) ||
            !writeString(out, entry.value) ||
            !writeNumber(out, expiry)) {
            out.close();
            std::remove(temp_filename.c_str());
            return false;
        }
    }

    out.flush();

    if (!out) {
        out.close();
        std::remove(temp_filename.c_str());
        return false;
    }

    out.close();

    if (!out) {
        std::remove(temp_filename.c_str());
        return false;
    }

    // Replace the old snapshot only after the new one is complete.
    if (std::rename(temp_filename.c_str(), filename.c_str()) != 0) {
        std::remove(temp_filename.c_str());
        return false;
    }

    return true;
}


bool Store::loadSnapshot(const std::string& filename) {
    std::ifstream in(filename, std::ios::binary);

    // No snapshot is not an error. Start with an empty database.
    if (!in) {
        return true;
    }

    char magic[8];

    in.read(magic, sizeof(magic));

    if (!in || !std::equal(magic, magic + 8, MAGIC)) {
        return false;
    }

    uint32_t version;
    uint64_t count;

    if (!readNumber(in, version) ||
        !readNumber(in, count)) {
        return false;
    }

    if (version != VERSION || count > MAX_ENTRIES) {
        return false;
    }

    // Load into a temporary map first.
    std::unordered_map<std::string, Entry> loaded_data;

    auto now = std::chrono::system_clock::now();

    for (uint64_t i = 0; i < count; i++) {
        std::string key;
        std::string value;
        int64_t expiry;

        if (!readString(in, key) ||
            !readString(in, value) ||
            !readNumber(in, expiry)) {
            return false;
        }

        Entry entry;
        entry.value = std::move(value);

        if (expiry != -1) {
            auto expiry_time =
                std::chrono::system_clock::time_point(
                    std::chrono::milliseconds(expiry)
                );

            // Do not restore keys that have already expired.
            if (expiry_time <= now) {
                continue;
            }

            entry.expires_at = expiry_time;
        }

        if (!loaded_data.emplace(std::move(key), std::move(entry)).second) {
            return false;
        }
    }

    // Reject unexpected trailing data.
    char extra;
    if (in.read(&extra, 1)) {
        return false;
    }

    if (!in.eof()) {
        return false;
    }

    // Replace the database only after the entire file is valid.
    std::lock_guard<std::mutex> lock(mtx);
    data = std::move(loaded_data);

    return true;
}

