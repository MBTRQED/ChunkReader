#include "tagger.h"

#include <cctype>

using namespace std;

namespace {

string lowerAscii(const string& s) {
    string out;
    out.reserve(s.size());
    for (char c : s) out += static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return out;
}

// 前一个"词"的词性（跳过标点）
Pos prevPos(const vector<Token>& toks, size_t i) {
    for (size_t k = i; k > 0; --k) {
        const Token& t = toks[k - 1];
        if (t.kind == Token::Kind::word) return t.tag;
    }
    return Pos::UNK;
}

// 后一个"词"的词性（跳过标点）
Pos nextPos(const vector<Token>& toks, size_t i) {
    for (size_t k = i + 1; k < toks.size(); ++k) {
        const Token& t = toks[k];
        if (t.kind == Token::Kind::word) return t.tag;
    }
    return Pos::UNK;
}

const char* kAuxWords[] = {
    "is", "are", "was", "were", "be", "been", "being",
    "am", "do", "does", "did", "have", "has", "had",
    "can", "could", "will", "would", "shall", "should",
    "may", "might", "must"
};

bool isAuxWord(const string& w) {
    for (const char* a : kAuxWords) {
        if (w == a) return true;
    }
    return false;
}

} // namespace

Pos PosTagger::tagOne(const vector<Token>& toks, size_t i) const {
    const Token& t = toks[i];

    if (t.kind == Token::Kind::punctuation) return Pos::PUNCT;
    if (t.kind == Token::Kind::nonascii) return Pos::UNK;

    const string word = lowerAscii(t.text);

    // 1) 词典
    Pos p = lex_.lookup(word);
    if (p == Pos::UNK) {
        // 2) 后缀兜底
        p = guessBySuffix(word);
    }

    // 3) 上下文修正
    const Pos prev = prevPos(toks, i);
    const Pos next = nextPos(toks, i);

    if (isAuxWord(word)) {
        p = Pos::AUX;
    } else if (prev == Pos::DET) {
        // 冠词后面：不可能是动词
        if (p == Pos::VERB || p == Pos::UNK) p = Pos::NOUN;
    } else if (prev == Pos::PREP) {
        // 介词后面：名词或代词
        if (p == Pos::VERB || p == Pos::UNK) p = Pos::NOUN;
    } else if (prev == Pos::AUX && p == Pos::UNK) {
        p = Pos::VERB;
    } else if (prev == Pos::ADJ && next == Pos::NOUN && p == Pos::UNK) {
        p = Pos::NOUN;
    }

    // 4) 代词表（词典里可能标成 PRON，没标到的常见词兜一下）
    if (p == Pos::UNK) {
        static const char* kPronouns[] = {
            "i", "you", "he", "she", "it", "we", "they",
            "me", "him", "her", "us", "them",
            "my", "your", "his", "its", "our", "their"
        };
        for (const char* pr : kPronouns) {
            if (word == pr) { p = Pos::PRON; break; }
        }
    }

    return p;
}

void PosTagger::tag(vector<Token>& toks) const {
    for (size_t i = 0; i < toks.size(); ++i) {
        toks[i].tag = tagOne(toks, i);
    }
}
