#include "store.hpp"

void Store::set(const std::string& key, const std::string& value) {
    std::lock_guard<std::mutex> lock(mtx);
    data[key] = value;
}

bool Store::get(const std::string& key, std::string& value) {
    std::lock_guard<std::mutex> lock(mtx);

    auto it = data.find(key);

    if (it == data.end()) {
        return false;
    }

    value = it->second;
    return true;
}

bool Store::del(const std::string& key) {
    std::lock_guard<std::mutex> lock(mtx);
    return data.erase(key) > 0;
}

bool Store::exists(const std::string& key) {
    std::lock_guard<std::mutex> lock(mtx);
    return data.find(key) != data.end();
}

int Store::size() const {
    std::lock_guard<std::mutex> lock(mtx);
    return static_cast<int>(data.size());
}