#include <stdexcept>
#include "database.h"

namespace{
    bool isWordChar(char c){
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')||(c >= '0' && c <= '9')|| (c=='_');
    }
    bool hasDifference(const std::vector<int>& from, const std::vector<int>& to, int n){
        size_t i = 0, j = 0;
        while (i < from.size() && j < to.size()) {
            int target = from[i] + n;
            if (to[j] < target) {
                j++;
            } else if (to[j] > target) {
                i++;
            } else {
                return true;
            }
        }
        return false;
    }
}

void Database::create(const std::string& name){
    if(collections.find(name)!=collections.end()){
        throw std::runtime_error("collection '" + name + "' already exists");
    }
    collections[name];
}

void Database::insert(const std::string& name, const std::string& document){
    auto it = collections.find(name);
    if(it==collections.end()){
        throw std::runtime_error("collection '" + name + "' doesn't exist");
    }
    Collection& col = it->second;
    int docId = static_cast<int>(col.documents.size());
    col.documents.push_back(document);

    std::string word;
    int position = 0;
    for(char c : document){
        if(isWordChar(c)){
            word+=c;
        }else if(!word.empty()){
            position++;
            col.index.add(word,docId,position);
            word.clear();
        }
    }
    if (!word.empty()){
        position++;
        col.index.add(word,docId,position);
    }
}

std::string Database::printIndex(const std::string& name){
   auto it = collections.find(name);
    if(it==collections.end()){
        throw std::runtime_error("collection '" + name + "' doesn't exist");
    }
    const Collection& col = it->second;

    std::string out;
    for(const IndexEntry& e : col.index.entries()){
        out += "\"" + e.word + "\":\n";
        for(const Posting& p : *e.postings){
            out+="  d"+std::to_string(p.docId+1)+ " -> [";
            for(size_t j=0; j<p.positions.size();j++){
                if(j>0) out += ", ";
                out += std::to_string(p.positions[j]);
            }
            out +="]\n";
        }
    }
    if(out.empty()) out ="Index is empty\n";
    return out;
}

std::vector<std::string> Database::search(const std::string& name, const std::optional<Query>& query){
    auto it = collections.find(name);
    if(it==collections.end()){
        throw std::runtime_error("collection '" + name + "' doesn't exist");
    }
    const Collection& col = it->second;
    std::vector<std::string> out;
    if(!query){
        return col.documents;
    }
    if (const auto* kw = std::get_if<KeywordQuery>(&*query)){
        const std::vector<Posting>* docs =col.index.find(kw->word);
        if(!docs) return {};
        for(const Posting& p : *docs){
            out.push_back(col.documents[p.docId]);
        }
    }else if(const auto* pq = std::get_if<PrefixQuery>(&*query)){
        std::vector<int> ids = col.index.findPrefix(pq->prefix, static_cast<int>(col.documents.size()));
        for(int i : ids){
            out.push_back(col.documents[i]);
        }
    }else if(const auto* dq = std::get_if<DistanceQuery>(&*query)){
        const std::vector<Posting>* a =col.index.find(dq->first);
        const std::vector<Posting>* b =col.index.find(dq->second);
        if (!a || !b) return {};

        size_t i = 0, j = 0;
        while (i < a->size() && j < b->size()) {
            const Posting& pa = (*a)[i];
            const Posting& pb = (*b)[j];
            if (pa.docId < pb.docId) {
                i++;
            } else if (pa.docId > pb.docId) {
                j++;
            } else {
                if (hasDifference(pa.positions, pb.positions, dq->distance) ||
                    hasDifference(pb.positions, pa.positions, dq->distance)) {
                    out.push_back(col.documents[pa.docId]);
                }
                i++;
                j++;
            }
        }
    }
    return out;
}
