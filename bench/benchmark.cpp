#include "../database.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <random>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;

double msSince(Clock::time_point start){
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

// Runs f at least minRuns times and at least minTotalMs in total; returns the average time of one run (ms).
double measure(const std::function<void()>& f, int minRuns = 3, double minTotalMs = 200.0){
    int runs = 0;
    auto start = Clock::now();
    do {
        f();
        runs++;
    } while (runs < minRuns || msSince(start) < minTotalMs);
    return msSince(start) / runs;
}

// ---------------------------------------------------------------- data generation

std::string randomWord(std::mt19937& rng){
    std::uniform_int_distribution<int> length(3, 10);
    std::uniform_int_distribution<int> letter(0, 25);
    std::string word(static_cast<size_t>(length(rng)), 'a');
    for (char& c : word) {
        c = static_cast<char>('a' + letter(rng));
    }
    return word;
}

// Words are taken with Zipf distribution (the k-th word has weight 1/k), like in a real text:
// a few very frequent words and a long tail of rare ones.
void generateFile(const std::string& path, size_t docs, size_t wordsPerDoc, size_t vocabularySize, unsigned seed = 42){
    std::mt19937 rng(seed);

    std::vector<std::string> vocabulary;
    std::unordered_set<std::string> used;
    while (vocabulary.size() < vocabularySize) {
        std::string w = randomWord(rng);
        if (used.insert(w).second) {
            vocabulary.push_back(w);
        }
    }

    std::vector<double> weights(vocabularySize);
    for (size_t i = 0; i < vocabularySize; i++) {
        weights[i] = 1.0 / static_cast<double>(i + 1);
    }
    std::discrete_distribution<size_t> pick(weights.begin(), weights.end());
    std::uniform_int_distribution<int> punctuation(0, 11);

    std::ofstream out(path);
    if (!out) {
        throw std::runtime_error("cannot create file '" + path + "'");
    }
    for (size_t d = 0; d < docs; d++) {
        for (size_t k = 0; k < wordsPerDoc; k++) {
            std::string w = vocabulary[pick(rng)];
            if (k == 0) {
                w[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(w[0])));
            }
            if (k > 0) out << ' ';
            out << w;
            int p = punctuation(rng);
            if (p == 0) out << ',';
            else if (p == 1) out << '.';
        }
        out << '\n';
    }
}

// ---------------------------------------------------------------- reading the file without the database

struct FileData {
    std::vector<std::string> lines;
    size_t bytes = 0;
};

FileData readLines(const std::string& path){
    std::ifstream in(path);
    if (!in) {
        throw std::runtime_error("cannot open file '" + path + "'");
    }
    FileData data;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.find_first_not_of(" \t") == std::string::npos) continue;
        data.bytes += line.size();
        data.lines.push_back(line);
    }
    return data;
}

bool isWordChar(char c){
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

// word -> number of documents that contain it (used only to choose queries)
std::vector<std::pair<std::string, size_t>> documentFrequencies(const std::vector<std::string>& docs){
    std::unordered_map<std::string, size_t> df;
    for (const std::string& doc : docs) {
        std::unordered_set<std::string> inDoc;
        std::string word;
        for (size_t i = 0; i <= doc.size(); i++) {
            char c = i < doc.size() ? doc[i] : ' ';
            if (isWordChar(c)) {
                word += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            } else if (!word.empty()) {
                inDoc.insert(word);
                word.clear();
            }
        }
        for (const std::string& w : inDoc) df[w]++;
    }
    std::vector<std::pair<std::string, size_t>> result(df.begin(), df.end());
    std::sort(result.begin(), result.end(), [](const auto& a, const auto& b) {
        if (a.second != b.second) return a.second > b.second;
        return a.first < b.first;
    });
    return result;
}

// ---------------------------------------------------------------- benchmark

struct Case {
    std::string label;
    Query query;
};

void printRule(){
    std::cout << std::string(96, '-') << "\n";
}

void run(const std::string& path){
    std::cout << std::fixed;

    // 1. loading
    auto start = Clock::now();
    FileData data = readLines(path);
    double readMs = msSince(start);

    Database db;
    const std::string name = "bench";
    db.create(name);
    start = Clock::now();
    size_t loaded = db.loadFile(name, path);
    double loadMs = msSince(start);

    CollectionStats s = db.stats(name);
    double indexMb = (static_cast<double>(s.trieNodes) * sizeof(TrieNode)
                    + static_cast<double>(s.postings) * sizeof(Posting)
                    + static_cast<double>(s.totalWords) * sizeof(int)) / (1024.0 * 1024.0);

    std::cout << "File: " << path << "\n";
    printRule();
    std::cout << "Documents:              " << loaded << "\n"
              << "Text size:              " << std::setprecision(2) << data.bytes / (1024.0 * 1024.0) << " MB\n"
              << "Words total:            " << s.totalWords << "\n"
              << "Unique words:           " << s.uniqueWords << "\n"
              << "Postings (word, doc):   " << s.postings << "\n"
              << "Trie nodes:             " << s.trieNodes << "  (sizeof(TrieNode) = " << sizeof(TrieNode) << " B)\n"
              << "Index memory (approx.): " << std::setprecision(2) << indexMb << " MB\n";
    printRule();
    std::cout << "Read file only (no index):     " << std::setprecision(1) << std::setw(9) << readMs << " ms\n"
              << "LOAD = read + build index:     " << std::setw(9) << loadMs << " ms\n"
              << "  -> indexing cost (approx.):  " << std::setw(9) << (loadMs - readMs) << " ms\n";
    printRule();

    // 2. choose queries from the data itself, so any input file works
    std::vector<std::pair<std::string, size_t>> df = documentFrequencies(data.lines);
    if (df.size() < 2) {
        throw std::runtime_error("the file must contain at least 2 different words");
    }
    const auto& frequent = df[0];
    const auto& second = df[1];
    const auto& medium = df[df.size() / 2];
    const auto& rare = df.back();
    const std::string missing = "zz_missing_word_zz";

    auto prefixOf = [](const std::string& w, size_t n) { return w.substr(0, std::min(n, w.size())); };
    auto docs = [](size_t n) { return " [in " + std::to_string(n) + " doc(s)]"; };

    std::vector<Case> cases = {
        {"word, frequent \"" + frequent.first + "\"" + docs(frequent.second), KeywordQuery{frequent.first}},
        {"word, medium \"" + medium.first + "\"" + docs(medium.second), KeywordQuery{medium.first}},
        {"word, rare \"" + rare.first + "\"" + docs(rare.second), KeywordQuery{rare.first}},
        {"word, missing \"" + missing + "\"", KeywordQuery{missing}},
        {"prefix, short \"" + prefixOf(frequent.first, 1) + "\"*", PrefixQuery{prefixOf(frequent.first, 1)}},
        {"prefix, long \"" + prefixOf(medium.first, 3) + "\"*", PrefixQuery{prefixOf(medium.first, 3)}},
        {"distance \"" + frequent.first + "\" <1> \"" + second.first + "\"", DistanceQuery{frequent.first, second.first, 1}},
        {"distance \"" + rare.first + "\" <2> \"" + frequent.first + "\"", DistanceQuery{rare.first, frequent.first, 2}},
    };

    // 3. index vs scan
    std::cout << std::left << std::setw(52) << "Query" << std::right
              << std::setw(7) << "found"
              << std::setw(12) << "index, us"
              << std::setw(12) << "scan, us"
              << std::setw(11) << "speedup"
              << "  check\n";
    printRule();

    bool allSame = true;
    for (const Case& c : cases) {
        std::optional<Query> q = c.query;
        std::vector<std::string> byIndex, byScan;
        double indexMs = measure([&] { byIndex = db.search(name, q); });
        double scanMs = measure([&] { byScan = db.searchScan(name, q); });
        bool same = byIndex == byScan;
        allSame = allSame && same;

        double speedup = indexMs > 0 ? scanMs / indexMs : 0.0;
        std::string label = c.label.size() > 50 ? c.label.substr(0, 47) + "..." : c.label;
        std::cout << std::left << std::setw(52) << label << std::right
                  << std::setw(7) << byIndex.size()
                  << std::setw(12) << std::setprecision(2) << indexMs * 1000.0
                  << std::setw(12) << std::setprecision(0) << scanMs * 1000.0
                  << std::setw(10) << std::setprecision(speedup >= 100 ? 0 : 1) << speedup << "x"
                  << "  " << (same ? "OK" : "MISMATCH") << "\n";
    }
    printRule();
    std::cout << (allSame ? "All results match the linear scan.\n"
                          : "WARNING: index and scan returned different results!\n");
}

void printUsage(){
    std::cout << "Usage:\n"
              << "  benchmark                         generate bench_data.txt and run\n"
              << "  benchmark <file>                  run on an existing file (one document per line)\n"
              << "  benchmark --generate <file> <docs> [words_per_doc=60] [vocabulary=30000]\n";
}

} // namespace

int main(int argc, char* argv[]){
    try {
        if (argc >= 2 && (std::string(argv[1]) == "--help" || std::string(argv[1]) == "-h")) {
            printUsage();
            return 0;
        }
        if (argc >= 2 && std::string(argv[1]) == "--generate") {
            if (argc < 4) {
                printUsage();
                return 1;
            }
            size_t docs = std::stoul(argv[3]);
            size_t words = argc > 4 ? std::stoul(argv[4]) : 60;
            size_t vocabulary = argc > 5 ? std::stoul(argv[5]) : 30000;
            generateFile(argv[2], docs, words, vocabulary);
            std::cout << "Generated " << docs << " documents into " << argv[2] << "\n";
            return 0;
        }

        std::string path;
        if (argc >= 2) {
            path = argv[1];
        } else {
            path = "bench_data.txt";
            std::cout << "Generating " << path << " (20000 documents x 60 words)...\n";
            generateFile(path, 20000, 60, 30000);
        }
        run(path);
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
