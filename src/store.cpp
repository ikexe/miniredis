
#include "store.hpp"

void Store::set(const std::string& key, const std::string& value) {
    data[key] = value;
}

bool Store::get(const std::string& key, std::string& value) {
    auto it = data.find(key);

    if (it == data.end()) {
        return false;
    }

    value = it->second;
    return true;
}

bool Store::del(const std::string& key) {
    return data.erase(key) > 0;
}

bool Store::exists(const std::string& key) {
    return data.find(key) != data.end();
}

int Store::size() const {
    return static_cast<int>(data.size());
}
