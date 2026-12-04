
#ifndef STORE_HPP
#define STORE_HPP

#include <string>
#include <unordered_map>
#include <mutex>
#include <chrono>
#include <optional>

enum class IncrStatus {
    SUCCESS,
    NOT_INTEGER,
    OVERFLOW
};

class Store {
private:
    struct Entry {
        std::string value;
        std::optional<std::chrono::system_clock::time_point> expires_at;
    };

    std::unordered_map<std::string, Entry> data;
    mutable std::mutex mtx;

    // Must be called while holding mtx.
    bool isExpired(const Entry& entry) const;

    // Must be called while holding mtx.
    bool removeIfExpired(const std::string& key);

public:
    void set(const std::string& key, const std::string& value);

    bool get(const std::string& key, std::string& value);

    bool del(const std::string& key);

    bool exists(const std::string& key);

    int size() const;

    IncrStatus incr(const std::string& key, long long& new_value);

    bool expire(const std::string& key, long long seconds);

    long long ttl(const std::string& key);

    bool persist(const std::string& key);

    bool saveSnapshot(const std::string& filename);

    bool loadSnapshot(const std::string& filename);
};

#endif
