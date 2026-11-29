#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#endif

#include <cstdio>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

#include "chunk.h"
#include "model.h"
#include "text.h"

using namespace std;

namespace {

const char* kUsage =
    "用法:\n"
    "  ChunkReader --json <文件>     输出语块 JSON\n"
    "  ChunkReader --logits <文件>   输出每个空隙的分数（用于与 Python 对齐）\n"
    "  选项: --rules                 强制使用规则打分（不加载模型）\n";

string escapeJson(const string& s) {
    string out;
    out.reserve(s.size() + 2);
    out += '"';
    for (char ch : s) {
        unsigned char c = static_cast<unsigned char>(ch);
        switch (ch) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out += ch;
                }
        }
    }
    out += '"';
    return out;
}

void printJson(const vector<string>& lines, const ChunkOptions& opt) {
    cout << "{\"sentences\":[";
    for (size_t i = 0; i < lines.size(); ++i) {
        if (i > 0) cout << ',';

        auto toks = tokenize(lines[i]);
        auto chunks = splitSentence(toks, opt);

        cout << "{\"chunks\":[";
        for (size_t k = 0; k < chunks.size(); ++k) {
            if (k > 0) cout << ',';

            int words = 0;
            for (size_t t = chunks[k].begin; t < chunks[k].end; ++t) {
                if (toks[t].kind == Token::Kind::word) ++words;
            }

            cout << "{\"text\":" << escapeJson(renderChunk(toks, chunks[k].begin, chunks[k].end))
                 << ",\"words\":" << words << "}";
        }
        cout << "]}";
    }
    cout << "]}" << endl;
}

// 逐空隙输出 "gap,score"（分号分隔），供 Python 端核对
void printLogits(const vector<string>& lines, const ChunkOptions& opt) {
    cout << fixed << setprecision(6);
    for (size_t i = 0; i < lines.size(); ++i) {
        auto toks = tokenize(lines[i]);
        bool first = true;
        for (size_t g = 0; g + 1 < toks.size(); ++g) {
            if (toks[g].kind != Token::Kind::word) continue;
            if (toks[g + 1].kind != Token::Kind::word) continue;

            const double s = (opt.model && opt.model->ready())
                             ? opt.model->score(toks, g)
                             : scoreGap(toks, g);
            if (!first) cout << ';';
            cout << g << ',' << s;
            first = false;
        }
        cout << '\n';
    }
}

} // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    _setmode(_fileno(stdout), _O_BINARY);
#endif

    string mode, path;
    bool forceRules = false;

    for (int i = 1; i < argc; ++i) {
        const string a = argv[i];
        if (a == "--rules") {
            forceRules = true;
        } else if (a == "--json" || a == "--logits") {
            mode = a;
            if (i + 1 < argc) path = argv[++i];
        }
    }

    if (mode.empty() || path.empty()) {
        cerr << kUsage;
        return 2;
    }

    ModelScorer model;
    ChunkOptions opt;

    if (!forceRules) {
        string err;
        if (!model.loadWeights("models/gap_model.txt", err)) {
            cerr << "[提示] " << err << "，改用规则打分\n";
        } else if (!model.loadFunctionWords("data/function_words.txt", err)) {
            cerr << "[提示] " << err << "，改用规则打分\n";
        }
        if (model.ready()) {
            opt.model = &model;
            opt.breakCost = 1.73;      // 与 Python 端 threshold=0.85 等价
            cerr << "[模型] 已加载 136 维权重\n";
        }
    } else {
        cerr << "[规则] 强制规则打分\n";
    }

    ifstream in(path, ios::binary);
    if (!in) {
        cerr << "打不开文件: " << path << "\n";
        return 2;
    }

    vector<string> lines;
    string line;
    bool first = true;
    while (getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();

        if (first && line.size() >= 3 &&
            static_cast<unsigned char>(line[0]) == 0xEF &&
            static_cast<unsigned char>(line[1]) == 0xBB &&
            static_cast<unsigned char>(line[2]) == 0xBF) {
            line.erase(0, 3);
        }
        first = false;

        if (!line.empty()) lines.push_back(line);
    }

    if (lines.empty()) {
        cerr << "文件是空的\n";
        return 3;
    }

    if (mode == "--json") {
        printJson(lines, opt);
    } else {
        printLogits(lines, opt);
    }
    return 0;
}
