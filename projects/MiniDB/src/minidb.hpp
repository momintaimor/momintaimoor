#pragma once

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace minidb {
enum class Sync { Durable, FixtureOnly };

struct Stats {
    std::uint64_t records{}, keys{}, valid_bytes{}, recovered_bytes{};
};

class Store {
public:
    explicit Store(const std::filesystem::path& path, Sync mode = Sync::Durable);
    ~Store();
    Store(const Store&) = delete;
    Store& operator=(const Store&) = delete;
    void put(const std::string& key, const std::string& value);
    void erase(const std::string& key);
    std::optional<std::string> get(const std::string& key);
    std::optional<std::string> scan(const std::string& key);
    std::vector<std::string> keys() const;
    Stats stats() const;

private:
    struct Entry { char op{}; std::string key, value; std::uint64_t next{}; };
    std::optional<Entry> read(std::uint64_t at, std::uint64_t end, bool positioned = false);
    void append(char op, const std::string& key, const std::string& value);
    void recover();
    void sync();
    void require_healthy() const;
    std::FILE* file_ = nullptr;
    Sync mode_;
    bool healthy_ = true;
    Stats stats_{};
    std::unordered_map<std::string,std::uint64_t> index_;
};
}
