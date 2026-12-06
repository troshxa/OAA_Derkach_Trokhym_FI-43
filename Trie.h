#pragma once
#include <string>
#include <vector>
#include <memory>



struct Posting
{
    int docId;
    std::vector<int> positions;
};

struct IndexEntry {
    std::string word;
    const std::vector<Posting>* postings;
};


struct TrieStats {
    size_t nodes = 0;
    size_t terms = 0;
    size_t postings = 0;
    size_t positions = 0;
};

struct TrieNode
{
    std::unique_ptr<TrieNode> children[37];
    std::vector<Posting> postings;
};


class Trie
{
private:
    TrieNode root;
    const TrieNode* findNode(const std::string& str) const;

public:
    void add(const std::string& word, int docId, int position);
    const std::vector<Posting>* find(const std::string& word) const;
    std::vector<int> findPrefix(const std::string& prefix,int docCount) const;
    std::vector<IndexEntry> entries() const;
    TrieStats stats() const;
};


