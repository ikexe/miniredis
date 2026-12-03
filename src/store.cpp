#include "store.hpp"
#include <charconv>
#include <limits>
#include <algorithm>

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
