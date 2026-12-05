#include "stats.h"

#include <algorithm>
#include <cstdio>
#include <iostream>

using namespace std;

namespace {

int wordsIn(const vector<Token>& toks, size_t begin, size_t end) {
    int n = 0;
    for (size_t i = begin; i < end; ++i) {
        if (toks[i].kind == Token::Kind::word) ++n;
    }
    return n;
}

const char* kPosOrder[] = {
    "DET", "ADJ", "NOUN", "VERB", "ADV", "PREP", "PRON",
    "CONJ", "AUX", "NUM", "PART", "PUNCT", "UNK"
};

} // namespace

void accumulate(ChunkStats& st, const vector<Token>& toks, const ChunkOptions& opt) {
    if (toks.empty()) return;

    ++st.sentences;

    // 词性分布（只统计词，不统计标点）
    for (const auto& t : toks) {
        if (t.kind != Token::Kind::word) continue;
        const int idx = static_cast<int>(t.tag);
        if (idx >= 0 && idx < 13) ++st.posCount[idx];
    }

    auto chunks = splitSentence(toks, opt);
    st.chunks += static_cast<int>(chunks.size());

    for (const auto& c : chunks) {
        const int w = wordsIn(toks, c.begin, c.end);
        st.words += w;

        if (st.minChunk == 0 || w < st.minChunk) st.minChunk = w;
        if (w > st.maxChunk) st.maxChunk = w;

        const int bucket = (w >= 11) ? 10 : (w - 1);
        if (bucket >= 0 && bucket <= 10) ++st.hist[bucket];
    }
}

void printStats(const ChunkStats& st, const string& title) {
    const double avg = st.chunks > 0
                       ? static_cast<double>(st.words) / static_cast<double>(st.chunks)
                       : 0.0;

    cout << "=== 统计: " << title << " ===\n";
    cout << "句子 " << st.sentences
         << " | 语块 " << st.chunks
         << " | 词数 " << st.words << "\n";

    if (st.chunks > 0) {
        char buf[128];
        snprintf(buf, sizeof(buf), "块长: 最短 %d 词, 最长 %d 词, 平均 %.2f 词\n",
                 st.minChunk, st.maxChunk, avg);
        cout << buf;
    }

    cout << "\n块长分布:\n";
    for (int i = 0; i < 11; ++i) {
        if (st.hist[i] == 0) continue;
        const int from = i + 1;
        const int to = (i == 10) ? -1 : from;
        cout << "  ";
        if (to == -1) {
            cout << from << "+ 词";
        } else {
            cout << from << " 词";
        }
        cout << " : " << st.hist[i] << "\n";
    }

    cout << "\n词性分布:\n";
    for (int i = 0; i < 13; ++i) {
        if (st.posCount[i] == 0) continue;
        cout << "  " << kPosOrder[i] << " : " << st.posCount[i] << "\n";
    }
}
