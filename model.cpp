#include "model.h"

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <unordered_set>

using namespace std;

namespace {

// 特征分组偏移，必须与 ml/features.py 一致
const int OFF_LEFT_FW    = 8;
const int OFF_RIGHT_FW   = 59;
const int OFF_LEFT_PUNCT = 110;
const int OFF_RIGHT_PUNCT = 117;
const int OFF_LEFT_SHAPE = 124;
const int OFF_RIGHT_SHAPE = 130;

// v2 追加
const int OFF_IS_PRONOUN = 136;
const int OFF_IS_REPORT = 137;
const int OFF_REPORT_PRON = 138;
const int OFF_SINCE_BUCKET = 139;
const int OFF_UNTIL_BUCKET = 144;

const unordered_set<string>& pronouns() {
    static const unordered_set<string> s = {
        "i", "you", "he", "she", "it", "we", "they",
        "me", "him", "her", "us", "them"
    };
    return s;
}

const unordered_set<string>& reportingVerbs() {
    static const unordered_set<string> s = {
        "say", "says", "said", "tell", "tells", "told",
        "think", "thinks", "thought", "know", "knows", "knew",
        "believe", "believes", "believed", "find", "finds", "found",
        "show", "shows", "showed", "feel", "feels", "felt",
        "hope", "hopes", "hoped", "guess", "mean", "means", "meant",
        "see", "sees", "saw", "want", "wants", "wanted",
        "decide", "decides", "decided", "agree", "agrees", "agreed",
        "promise", "promises", "promised", "explain", "explains", "explained"
    };
    return s;
}

int bucket5(int n) {
    if (n <= 2) return 0;
    if (n <= 4) return 1;
    if (n <= 6) return 2;
    if (n <= 8) return 3;
    return 4;
}

// UTF-8 字符数（不是字节数），与 Python 的 len(str) 对齐
int charCount(const string& s) {
    int n = 0;
    for (unsigned char c : s) {
        if ((c & 0xC0) != 0x80) ++n;   // 跳过续字节
    }
    return n;
}

string lowerAscii(const string& s) {
    string out;
    out.reserve(s.size());
    for (char c : s) out += static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return out;
}

int punctClass(const Token& t) {
    if (t.kind != Token::Kind::punctuation) return 0;
    const string& s = t.text;
    if (s == ",") return 1;
    if (s == "." || s == "!" || s == "?" || s == "…") return 2;
    if (s == ";" || s == ":") return 3;
    if (s == "-" || s == "—" || s == "–") return 4;
    if (s == "\"" || s == "'" || s == "(" || s == ")" ||
        s == "[" || s == "]" || s == "{" || s == "}" ||
        s == "“" || s == "”" || s == "‘" || s == "’" ||
        s == "«" || s == "»") {
        return 5;
    }
    return 6;
}

int shapeOf(const Token& t) {
    const string& s = t.text;
    bool hasDigit = false, hasLower = false, hasUpper = false;
    for (unsigned char c : s) {
        if (isdigit(c)) hasDigit = true;
        else if (islower(c)) hasLower = true;
        else if (isupper(c)) hasUpper = true;
    }

    if (hasDigit) return 3;
    if (charCount(s) <= 2) return 4;
    if (hasUpper && !hasLower) return 2;

    // 首字母大写、其余小写
    bool firstUpper = !s.empty() && isupper(static_cast<unsigned char>(s[0]));
    bool restLower = true;
    for (size_t i = 1; i < s.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (isalpha(c) && !islower(c)) { restLower = false; break; }
    }
    if (firstUpper && restLower) return 1;
    if (!hasUpper) return 0;
    return 5;
}

} // namespace

bool ModelScorer::loadWeights(const string& path, string& err) {
    ifstream in(path);
    if (!in) {
        err = "打不开模型文件: " + path;
        return false;
    }

    string line;
    if (!getline(in, line) || line.find("chunkreader-gap-model") == string::npos) {
        err = "模型文件头不对: " + path;
        return false;
    }

    int dim = 0;
    double bias = 0.0;
    vector<pair<int, double>> sparse;

    while (getline(in, line)) {
        if (line.empty()) continue;
        istringstream iss(line);
        string key;
        iss >> key;
        if (key == "dim") {
            iss >> dim;
        } else if (key == "bias") {
            iss >> bias;
        } else {
            int idx = atoi(key.c_str());
            double val = 0.0;
            if (!(iss >> val)) continue;
            if (idx >= 0 && idx < kDim) sparse.push_back({idx, val});
        }
    }

    if (dim != kDim) {
        err = "模型维度不是 " + to_string(kDim) + "，实际: " + to_string(dim);
        return false;
    }

    w_.assign(kDim, 0.0);
    for (auto& kv : sparse) w_[kv.first] = kv.second;
    bias_ = bias;
    return true;
}

bool ModelScorer::loadFunctionWords(const string& path, string& err) {
    ifstream in(path);
    if (!in) {
        err = "打不开功能词表: " + path;
        return false;
    }

    fw_.clear();
    string line;
    int k = 1;
    while (getline(in, line)) {
        // 去掉行尾 \r 和可能的 BOM
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (k == 1 && line.size() >= 3 &&
            static_cast<unsigned char>(line[0]) == 0xEF &&
            static_cast<unsigned char>(line[1]) == 0xBB &&
            static_cast<unsigned char>(line[2]) == 0xBF) {
            line.erase(0, 3);
        }
        if (line.empty()) continue;
        fw_[lowerAscii(line)] = k;
        ++k;
    }

    if (k - 1 != 50) {
        err = "功能词表应为 50 个，实际: " + to_string(k - 1);
        return false;
    }
    return true;
}

double ModelScorer::score(const vector<Token>& toks, size_t gap) const {
    if (w_.empty() || fw_.empty()) return 0.0;
    if (gap + 1 >= toks.size()) return 0.0;

    const Token& L = toks[gap];
    const Token& R = toks[gap + 1];
    if (L.kind != Token::Kind::word || R.kind != Token::Kind::word) return 0.0;

    const int n = static_cast<int>(toks.size());

    // rank / total：该空隙在"词间空隙"里的序号与总数
    int rank = 0, total = 0;
    for (int i = 0; i + 1 < n; ++i) {
        if (toks[i].kind == Token::Kind::word && toks[i + 1].kind == Token::Kind::word) {
            if (i < static_cast<int>(gap)) ++rank;
            ++total;
        }
    }

    // since：从 gap 往左到标点为止的词数（含 L）
    int since = 0;
    for (int i = static_cast<int>(gap); i >= 0; --i) {
        if (toks[i].kind == Token::Kind::punctuation) break;
        if (toks[i].kind == Token::Kind::word) ++since;
    }

    // until：从 R 往右到标点为止的词数（含 R）
    int until = 0;
    for (int i = static_cast<int>(gap) + 1; i < n; ++i) {
        if (toks[i].kind == Token::Kind::punctuation) break;
        if (toks[i].kind == Token::Kind::word) ++until;
    }

    // 左右最近的标点类别
    int leftP = 0, rightP = 0;
    for (int i = static_cast<int>(gap); i >= 0; --i) {
        if (toks[i].kind == Token::Kind::punctuation) { leftP = punctClass(toks[i]); break; }
    }
    for (int i = static_cast<int>(gap) + 1; i < n; ++i) {
        if (toks[i].kind == Token::Kind::punctuation) { rightP = punctClass(toks[i]); break; }
    }

    vector<double> v(kDim, 0.0);

    v[0] = total > 1 ? static_cast<double>(rank) / (total - 1) : 0.0;
    v[1] = (since < 12 ? since : 12) / 12.0;
    v[2] = (until < 30 ? until : 30) / 30.0;
    v[3] = (n < 40 ? n : 40) / 40.0;
    v[4] = (charCount(L.text) < 15 ? charCount(L.text) : 15) / 15.0;
    v[5] = (charCount(R.text) < 15 ? charCount(R.text) : 15) / 15.0;
    v[6] = (rank == total - 1) ? 1.0 : 0.0;
    v[7] = (since >= 8) ? 1.0 : 0.0;

    auto fwIndex = [&](const string& w) -> int {
        auto it = fw_.find(lowerAscii(w));
        return it == fw_.end() ? 0 : it->second;
    };

    v[OFF_LEFT_FW + fwIndex(L.text)] = 1.0;
    v[OFF_RIGHT_FW + fwIndex(R.text)] = 1.0;
    v[OFF_LEFT_PUNCT + leftP] = 1.0;
    v[OFF_RIGHT_PUNCT + rightP] = 1.0;
    v[OFF_LEFT_SHAPE + shapeOf(L)] = 1.0;
    v[OFF_RIGHT_SHAPE + shapeOf(R)] = 1.0;

    // v2：代词 / 报告动词 / 组合 / 长度分桶
    const string lw = lowerAscii(L.text);
    const string rw = lowerAscii(R.text);
    const bool isPron = pronouns().count(rw) > 0;
    const bool isRep = reportingVerbs().count(lw) > 0;

    v[OFF_IS_PRONOUN] = isPron ? 1.0 : 0.0;
    v[OFF_IS_REPORT] = isRep ? 1.0 : 0.0;
    v[OFF_REPORT_PRON] = (isRep && isPron) ? 1.0 : 0.0;
    v[OFF_SINCE_BUCKET + bucket5(since)] = 1.0;
    v[OFF_UNTIL_BUCKET + bucket5(until)] = 1.0;

    double s = bias_;
    for (int i = 0; i < kDim; ++i) s += w_[i] * v[i];
    return s;
}
