#pragma once
#include <optional>
#include <string>
#include <vector>
#include <unordered_map>

#include "command.h"
#include "Trie.h"

struct Collection
{
    std::vector<std::string> documents;
    Trie index;
};


class Database {
private:
    std::unordered_map<std::string, Collection> collections;
public:
    void create(const std::string& name);
    void insert(const std::string& name, const std::string& document);
    std::string printIndex(const std::string& name);
    std::vector<std::string> search(const std::string& name, const std::optional<Query>& query);
};
