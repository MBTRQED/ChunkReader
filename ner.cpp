#include "ner.h"

#include <algorithm>
#include <cctype>
#include <set>

using namespace std;

namespace {

const set<string>& titles() {
    static const set<string> s = {
        "mr", "mrs", "ms", "dr", "prof", "sir", "madam",
        "captain", "col", "gen", "rev", "lord", "lady"
    };
    return s;
}

// 这些词出现在大写序列第二位时，说明是机构/地名而不是人名
const set<string>& orgWords() {
    static const set<string> s = {
        "university", "college", "school", "institute", "street", "road",
        "avenue", "city", "river", "park", "bay", "hospital", "company",
        "inc", "ltd", "corp", "group", "bank", "airlines", "times"
    };
    return s;
}

string lowerAscii(const string& s) {
    string out;
    out.reserve(s.size());
    for (char c : s) out += static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return out;
}

// 去掉缩写尾部的句点：Mr. -> mr
string normalize(const string& s) {
    string t = s;
    while (!t.empty() && (t.back() == '.' || t.back() == ',')) t.pop_back();
    return lowerAscii(t);
}

bool isCapWord(const Token& t) {
    return t.kind == Token::Kind::word && !t.text.empty() &&
           isupper(static_cast<unsigned char>(t.text[0]));
}

bool isTitle(const Token& t) {
    if (t.kind != Token::Kind::word) return false;
    return titles().count(normalize(t.text)) > 0;
}

bool isTerminal(const Token& t) {
    if (t.kind != Token::Kind::punctuation || t.text.empty()) return false;
    const char c = t.text[0];
    return c == '.' || c == '!' || c == '?' || c == ';' || c == ':';
}

// 句首位置（前面没有词，或前一个 token 是句末标点）
bool atSentenceStart(const vector<Token>& toks, size_t i) {
    for (size_t k = i; k > 0; --k) {
        const Token& prev = toks[k - 1];
        if (prev.kind != Token::Kind::word && prev.kind != Token::Kind::nonascii) {
            if (isTerminal(prev)) return true;
            continue;
        }
        return false;
    }
    return true;
}

// 专有名词候选：大写，且是词典里的 PROPN，或者词典里根本没有
bool isProperCandidate(const Token& t, const Lexicon* lex) {
    if (!isCapWord(t)) return false;
    if (lex == nullptr) return true;
    if (lex->isProper(t.text)) return true;
    return !lex->has(t.text);
}

} // namespace

vector<Entity> findPersons(const vector<Token>& toks, const Lexicon* lex) {
    vector<Entity> out;

    for (size_t i = 0; i < toks.size(); ++i) {
        const Token& t = toks[i];

        // 规则 1：称谓 + 大写词（可以有中间名首字母）
        if (isTitle(t) && i + 1 < toks.size() && isCapWord(toks[i + 1])) {
            size_t end = i + 2;
            // Mr. John Smith 这种三词形式
            for (size_t k = 0; k < 2 && end < toks.size(); ++k) {
                if (!isCapWord(toks[end])) break;
                if (orgWords().count(normalize(toks[end].text))) break;
                ++end;
            }
            out.push_back({ i, end, EntityType::Person });
            i = end - 1;
            continue;
        }

        // 规则 2：句中连续的未登录大写词
        if (isProperCandidate(t, lex) && !atSentenceStart(toks, i)) {
            size_t end = i + 1;
            while (end < toks.size() && isProperCandidate(toks[end], lex) && end - i < 3) {
                if (orgWords().count(normalize(toks[end].text))) break;
                ++end;
            }
            if (end - i >= 2) {
                out.push_back({ i, end, EntityType::Person });
                i = end - 1;
                continue;
            }
        }
    }

    return out;
}

namespace {

int wordsIn(const vector<Token>& toks, size_t begin, size_t end) {
    int n = 0;
    for (size_t i = begin; i < end && i < toks.size(); ++i) {
        if (toks[i].kind == Token::Kind::word) ++n;
    }
    return n;
}

} // namespace

vector<Chunk> snapAcrossEntities(const vector<Chunk>& chunks,
                                 const vector<Entity>& ents,
                                 int minWords,
                                 const vector<Token>& toks) {
    if (chunks.empty() || ents.empty()) return chunks;

    vector<Chunk> out = chunks;

    for (const auto& e : ents) {
        for (size_t k = 0; k + 1 < out.size(); ++k) {
            const size_t cut = out[k].end;
            if (cut <= e.begin || cut >= e.end) continue;   // 边界不在实体内部

            // 先试实体起点；左侧太短就退到实体终点
            size_t newCut = e.begin;
            if (wordsIn(toks, out[k].begin, e.begin) < minWords) {
                newCut = e.end;
            }
            out[k].end = newCut;
            out[k + 1].begin = newCut;
        }
    }

    return out;
}
