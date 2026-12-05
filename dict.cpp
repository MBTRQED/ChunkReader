#include "dict.h"

#include <cctype>
#include <cstring>
#include <fstream>
#include <sstream>

using namespace std;

namespace {

// UD 的 UPOS 标签 → 我们的简化标签集
Pos mapUpos(const string& tag) {
    if (tag == "DET") return Pos::DET;
    if (tag == "ADJ") return Pos::ADJ;
    if (tag == "NOUN" || tag == "PROPN") return Pos::NOUN;
    if (tag == "VERB") return Pos::VERB;
    if (tag == "ADV") return Pos::ADV;
    if (tag == "ADP") return Pos::PREP;
    if (tag == "PRON") return Pos::PRON;
    if (tag == "CCONJ" || tag == "SCONJ") return Pos::CONJ;
    if (tag == "AUX") return Pos::AUX;
    if (tag == "NUM") return Pos::NUM;
    if (tag == "PART") return Pos::PART;
    if (tag == "PUNCT") return Pos::PUNCT;
    return Pos::UNK;
}

string lowerAscii(const string& s) {
    string out;
    out.reserve(s.size());
    for (char c : s) out += static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return out;
}

bool endsWith(const string& s, const char* suffix) {
    const size_t n = strlen(suffix);
    if (s.size() < n) return false;
    return s.compare(s.size() - n, n, suffix) == 0;
}

} // namespace

bool Lexicon::load(const string& path, string& err) {
    ifstream in(path);
    if (!in) {
        err = "打不开词典: " + path;
        return false;
    }

    map_.clear();
    string line;
    int lineno = 0;

    while (getline(in, line)) {
        ++lineno;
        if (!line.empty() && line.back() == '\r') line.pop_back();

        // 跳过 BOM
        if (lineno == 1 && line.size() >= 3 &&
            static_cast<unsigned char>(line[0]) == 0xEF &&
            static_cast<unsigned char>(line[1]) == 0xBB &&
            static_cast<unsigned char>(line[2]) == 0xBF) {
            line.erase(0, 3);
        }
        if (line.empty() || line[0] == '#') continue;

        const size_t tab = line.find('\t');
        if (tab == string::npos) continue;

        const string word = lowerAscii(line.substr(0, tab));
        const string tag = line.substr(tab + 1);
        if (word.empty()) continue;

        map_[word] = mapUpos(tag);
        proper_[word] = (tag == "PROPN");
    }

    if (map_.empty()) {
        err = "词典是空的: " + path;
        return false;
    }
    return true;
}

Pos Lexicon::lookup(const string& word) const {
    auto it = map_.find(lowerAscii(word));
    if (it == map_.end()) return Pos::UNK;
    return it->second;
}

bool Lexicon::has(const string& word) const {
    return map_.find(lowerAscii(word)) != map_.end();
}

bool Lexicon::isProper(const string& word) const {
    auto it = proper_.find(lowerAscii(word));
    return it != proper_.end() && it->second;
}

Pos guessBySuffix(const string& word) {
    const string w = lowerAscii(word);
    if (w.size() < 4) return Pos::UNK;

    // 名词后缀
    if (endsWith(w, "tion") || endsWith(w, "sion") || endsWith(w, "ment") ||
        endsWith(w, "ness") || endsWith(w, "ity") || endsWith(w, "ance") ||
        endsWith(w, "ence") || endsWith(w, "ship") || endsWith(w, "hood") ||
        endsWith(w, "ism") || endsWith(w, "ist")) {
        return Pos::NOUN;
    }

    // 形容词后缀
    if (endsWith(w, "ous") || endsWith(w, "ful") || endsWith(w, "ive") ||
        endsWith(w, "able") || endsWith(w, "ible") || endsWith(w, "less") ||
        endsWith(w, "ish") || endsWith(w, "ary")) {
        return Pos::ADJ;
    }

    // 动词后缀
    if (endsWith(w, "ize") || endsWith(w, "ise") || endsWith(w, "ify")) {
        return Pos::VERB;
    }
    if (w.size() > 5 && (endsWith(w, "ing") || endsWith(w, "ed"))) {
        return Pos::VERB;
    }

    // 副词后缀（friendly 之类会误判，接受）
    if (w.size() > 5 && endsWith(w, "ly")) {
        return Pos::ADV;
    }

    return Pos::UNK;
}
