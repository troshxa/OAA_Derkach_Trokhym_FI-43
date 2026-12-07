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

struct CollectionStats {
    size_t documents;
    size_t uniqueWords;
    size_t totalWords;
    size_t postings;
    size_t trieNodes;
};


class Database {
private:
    std::unordered_map<std::string, Collection> collections;
public:
    void create(const std::string& name);
    void insert(const std::string& name, const std::string& document);
    std::string printIndex(const std::string& name);
    std::vector<std::string> search(const std::string& name, const std::optional<Query>& query);

    size_t loadFile(const std::string& name, const std::string& path);
    std::vector<std::string> searchScan(const std::string& name, const std::optional<Query>& query) const;
    CollectionStats stats(const std::string& name) const;
};
