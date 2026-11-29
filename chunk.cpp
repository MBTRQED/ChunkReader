#include "chunk.h"

#include <algorithm>
#include <cctype>

#include "model.h"

using namespace std;

namespace {

const char* kCues[] = {
    "that", "which", "who", "whom", "whose", "when", "where", "while",
    "because", "although", "though", "if", "unless", "since", "after",
    "before", "until", "but", "yet", "however", "therefore", "thus",
    "meanwhile", "moreover", "furthermore", "nevertheless", "instead",
    "otherwise", "as"
};

// 这些词通常"粘"在前面的成分上，前面断开是错的
const char* kStickyRight[] = {
    "the", "a", "an", "this", "these", "those",
    "my", "your", "his", "her", "its", "our", "their",
    "of", "to", "in", "on", "at", "for", "with", "by", "from",
    "and", "or", "not"
};

const char* kDeterminers[] = {
    "the", "a", "an", "this", "that", "these", "those",
    "my", "your", "his", "her", "its", "our", "their"
};

const char* kPreps[] = {
    "of", "in", "on", "at", "for", "with", "by", "from", "about",
    "to", "into", "over", "under", "between", "among", "during",
    "against", "through", "without", "within"
};

bool contains(const char* const* arr, size_t n, const string& w) {
    for (size_t i = 0; i < n; ++i) {
        if (w == arr[i]) return true;
    }
    return false;
}

string lower(const string& s) {
    string out;
    out.reserve(s.size());
    for (char c : s) out += static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return out;
}

// 从 gap 往左数，到上一个标点为止有多少个词（含 toks[gap] 本身）
int wordsSincePunct(const vector<Token>& toks, size_t gap) {
    int n = 0;
    for (size_t k = gap + 1; k > 0; --k) {
        const Token& t = toks[k - 1];
        if (t.kind == Token::Kind::punctuation) break;
        if (t.kind == Token::Kind::word) ++n;
    }
    return n;
}

// 每断一次的代价：只有明显值得断的位置才断
const double kBreakCost = 1.5;

} // namespace

double scoreGap(const vector<Token>& toks, size_t gap) {
    if (gap + 1 >= toks.size()) return 0.0;

    const Token& left = toks[gap];
    const Token& right = toks[gap + 1];
    if (left.kind != Token::Kind::word || right.kind != Token::Kind::word) return 0.0;

    const string lw = lower(left.text);
    const string rw = lower(right.text);

    double s = 0.0;

    // 从句引导词前：强信号
    if (contains(kCues, sizeof(kCues) / sizeof(kCues[0]), rw)) s += 4.0;

    // 这些词前面断开是错的（"a way | to escape"、"we | did"）
    if (contains(kStickyRight, sizeof(kStickyRight) / sizeof(kStickyRight[0]), rw)) s -= 2.5;

    // 冠词后不断（"the | book"）
    if (contains(kDeterminers, sizeof(kDeterminers) / sizeof(kDeterminers[0]), lw)) s -= 2.0;

    // 介词后不断（"of | the"）
    if (contains(kPreps, sizeof(kPreps) / sizeof(kPreps[0]), lw)) s -= 2.0;

    // 长词后面略倾向断
    if (left.text.size() >= 8) s += 0.3;

    // 距离标点越远，越倾向于断（防止一口气读 20 个词）
    const int since = wordsSincePunct(toks, gap);
    if (since >= 6) s += 0.3 * (since - 6);

    return s;
}

vector<Chunk> splitSentence(const vector<Token>& toks, const ChunkOptions& opt) {
    vector<Chunk> out;
    if (toks.empty()) return out;

    size_t i = 0;
    while (i < toks.size()) {
        // 跳过非词 token（标点），找到一段连续词
        while (i < toks.size() && toks[i].kind != Token::Kind::word) ++i;
        const size_t start = i;
        while (i < toks.size() && toks[i].kind == Token::Kind::word) ++i;
        const size_t end = i;
        if (end <= start) break;

        const int m = static_cast<int>(end - start);
        if (m <= opt.minWords) {
            out.push_back({ start, end, 0.0 });
            continue;
        }

        // DP：best[j] = 前 j 个词的最优得分
        vector<double> best(m + 1, -1e18);
        vector<int> prev(m + 1, -1);
        best[0] = 0.0;

        for (int j = 1; j <= m; ++j) {
            const int lo = max(0, j - opt.maxWords);
            const int hi = j - opt.minWords;
            for (int k = lo; k <= hi; ++k) {
                if (best[k] <= -1e17) continue;

                // 在 run[k..j) 之前断开：gap = start + k - 1
                // 每断一次要付 breakCost，避免"有机会就断"
                double gain = 0.0;
                if (k > 0) {
                    const size_t gap = start + static_cast<size_t>(k) - 1;
                    const double base = (opt.model && opt.model->ready())
                                        ? opt.model->score(toks, gap)
                                        : scoreGap(toks, gap);
                    gain = base - opt.breakCost;
                }

                const double cand = best[k] + gain;
                if (cand > best[j]) {
                    best[j] = cand;
                    prev[j] = k;
                }
            }
        }

        // 回溯出断点（相对 run 的位置）
        vector<int> cuts;
        if (best[m] <= -1e17) {
            out.push_back({ start, end, 0.0 });
            continue;
        }
        for (int p = m; p > 0 && prev[p] >= 0; p = prev[p]) {
            if (p != m) cuts.push_back(p);
        }
        sort(cuts.begin(), cuts.end());

        size_t b = start;
        for (int c : cuts) {
            out.push_back({ b, start + static_cast<size_t>(c), 0.0 });
            b = start + static_cast<size_t>(c);
        }
        out.push_back({ b, end, 0.0 });
    }

    // 把两个语块之间的标点并到前一块，避免出现只有标点的块
    for (size_t k = 0; k + 1 < out.size(); ++k) {
        out[k].end = out[k + 1].begin;
    }
    if (!out.empty()) out.back().end = toks.size();

    return out;
}

string renderChunk(const vector<Token>& toks, size_t begin, size_t end) {
    string s;
    for (size_t i = begin; i < end && i < toks.size(); ++i) {
        const Token& t = toks[i];
        if (t.kind == Token::Kind::punctuation) {
            const string& p = t.text;
            const bool tight = (p == "," || p == "." || p == "!" || p == "?" ||
                                p == ";" || p == ":" || p == "-" || p == "'");
            if (!tight && !s.empty()) s += ' ';
            s += p;
        } else {
            if (!s.empty()) s += ' ';
            s += t.text;
        }
    }
    return s;
}
