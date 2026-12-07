#include "Trie.h"
#include <cctype>
#include <stdexcept>
#include <algorithm>



namespace
{
    int charToIndex(char c){
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (c >= '0' && c <= '9') return c - '0';          
        if (c == '_')             return 10;               
        if (c >= 'a' && c <= 'z') return 11 + (c - 'a');  
        throw std::runtime_error("invalid character in word: '" + std::string(1, c) + "'");
    }
    char indexToChar(int i){
        if (i >= 0 && i <= 9)   return static_cast<char>('0' + i);
        if (i == 10)            return '_';
        if (i >= 11 && i <= 36) return static_cast<char>('a' + (i - 11));
        throw std::out_of_range("invalid child index");
    }
    void collectDocIds(const TrieNode& node, std::vector<bool>& seen){
        for (const Posting& p : node.postings) {
            seen[p.docId]=true;
        }
        for (const auto& child : node.children) {
            if (child) {
                collectDocIds(*child, seen);
            }
        }
    }
    void collectEntries(const TrieNode& node, std::string& current, std::vector<IndexEntry>& out){
        if (!node.postings.empty()) {
            out.push_back({current, &node.postings});
        }
        for (int i = 0; i < 37; ++i) {
            if (node.children[i]) {
                current.push_back(indexToChar(i));
                collectEntries(*node.children[i], current, out);
                current.pop_back();
            }
        }
    }
    void countStats(const TrieNode& node, TrieStats& stats){
        stats.nodes++;
        if (!node.postings.empty()) {
            stats.terms++;
        }
        stats.postings += node.postings.size();
        for (const Posting& p : node.postings) {
            stats.positions += p.positions.size();
        }
        for (const auto& child : node.children) {
            if (child) {
                countStats(*child, stats);
            }
        }
    }
}

void Trie::add(const std::string& word, int docId, int position){
    TrieNode* cur = &root;
    for(char c : word){
        int i =charToIndex(c);
        if(!cur->children[i]){
            cur->children[i]=std::make_unique<TrieNode>();
        }
        cur = cur->children[i].get();
    }
    if(!cur->postings.empty() && cur->postings.back().docId==docId){
            cur->postings.back().positions.push_back(position);      
    }else{
        cur->postings.push_back({docId,{position}});
    }
}


const TrieNode* Trie::findNode(const std::string& str) const{
    const TrieNode* cur = &root;
    for(char c : str){
        int i =charToIndex(c);
        if(!cur->children[i]){
            return nullptr;
        }
        cur = cur->children[i].get();
    }
    return cur;
}

const std::vector<Posting>* Trie::find(const std::string& word) const{
    const TrieNode* node = findNode(word);
    if (!node || node->postings.empty()) {
        return nullptr;
    }
    return &node->postings;
}

std::vector<int> Trie::findPrefix(const std::string& prefix,int docCount) const{
    const TrieNode* node = findNode(prefix);
    if (!node) {
        return {};
    }
    std::vector<bool> seen(docCount,false);
    collectDocIds(*node,seen);
    std::vector<int> result;
    for(int i =0; i <docCount;i++){
        if(seen[i]) result.push_back(i);
    }
    return result;
}

std::vector<IndexEntry> Trie::entries() const{
    std::string current;
    std::vector<IndexEntry> out;
    collectEntries(root, current, out);
    return out;
}

TrieStats Trie::stats() const{
    TrieStats result;
    countStats(root, result);
    return result;
}
