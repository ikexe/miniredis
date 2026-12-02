#ifndef STORE_HPP
#define STORE_HPP

#include <string>
#include <unordered_map>
#include <mutex>

class Store {
private:
    std::unordered_map<std::string, std::string> data;
    mutable std::mutex mtx;

public:
    void set(const std::string& key, const std::string& value);

    bool get(const std::string& key, std::string& value);

    bool del(const std::string& key);

    bool exists(const std::string& key);

    int size() const;
};

#endif