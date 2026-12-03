#include <stdexcept>
#include "database.h"

namespace{
    bool isWordChar(char c){
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')||(c >= '0' && c <= '9')|| (c=='_');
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
        throw std::runtime_error("collection '" + name + "' doesn't exists");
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
    return "";
}

std::vector<std::string> Database::search(const std::string& name, const std::optional<Query>& query){
    return {};
}
