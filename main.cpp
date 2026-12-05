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
#include "dict.h"
#include "model.h"
#include "ner.h"
#include "report.h"
#include "stats.h"
#include "tagger.h"
#include "text.h"
#include "timer.h"

using namespace std;

int runTests();      // 定义在 tests.cpp

namespace {

const PosTagger* g_tagger = nullptr;
const Lexicon* g_lex = nullptr;

// 分词 + 词性标注（词典没加载时只分词）
vector<Token> analyzeLine(const string& line) {
    auto toks = tokenize(line);
    mergeAbbreviations(toks);      // Dr. / Prof. / J. 这类合并成一个词
    mergeNumberColons(toks);       // 12:30 这类合并成一个词
    mergeQuotes(toks);             // 引号并入相邻词，避免被当成断点
    if (g_tagger) g_tagger->tag(toks);
    return toks;
}

// 每行先分词，再按句末标点切成句子
vector<vector<Token>> collectSentences(const vector<string>& lines) {
    vector<vector<Token>> sents;
    for (const auto& line : lines) {
        auto toks = analyzeLine(line);
        for (auto& s : splitSentences(toks)) sents.push_back(std::move(s));
    }
    return sents;
}

// 切块 + 人名合并：保证不会得到 John | Smith
vector<Chunk> chunksFor(const vector<Token>& toks, const ChunkOptions& opt) {
    auto chunks = splitSentence(toks, opt);
    auto ents = findPersons(toks, g_lex);
    if (!ents.empty()) chunks = snapAcrossEntities(chunks, ents, opt.minWords, toks);
    return chunks;
}

const char* kUsage =
    "用法:\n"
    "  ChunkReader --json <文件>     输出语块 JSON\n"
    "  ChunkReader --read <文件>     跟读模式：逐块计时，结束出报告\n"
    "  ChunkReader --logits <文件>   输出每个空隙的分数（用于与 Python 对齐）\n"
    "  ChunkReader --pos <文件>      输出每个词的词性\n"
    "  ChunkReader --stats <文件>    输出语料统计（块长分布、词性分布）\n"
    "  ChunkReader --ner <文件>      识别人名\n"
    "  ChunkReader --test            运行单元测试\n"
    "  选项: --rules                 强制使用规则打分（不加载模型）\n"
    "        -o <文件>               把 JSON 直接写入文件（UTF-8 无 BOM）\n";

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

void writeJson(ostream& os, const vector<vector<Token>>& sents, const ChunkOptions& opt) {
    os << "{\"sentences\":[";
    for (size_t i = 0; i < sents.size(); ++i) {
        if (i > 0) os << ',';

        const auto& toks = sents[i];
        auto chunks = chunksFor(toks, opt);
        const auto ents = findPersons(toks, g_lex);

        os << "{\"chunks\":[";
        for (size_t k = 0; k < chunks.size(); ++k) {
            if (k > 0) os << ',';

            int words = 0;
            for (size_t t = chunks[k].begin; t < chunks[k].end; ++t) {
                if (toks[t].kind == Token::Kind::word) ++words;
            }

            os << "{\"text\":" << escapeJson(renderChunk(toks, chunks[k].begin, chunks[k].end))
               << ",\"words\":" << words;

            // 这一块里包含的人名（供前端单独着色）
            vector<string> names;
            for (const auto& e : ents) {
                if (e.begin >= chunks[k].begin && e.end <= chunks[k].end) {
                    names.push_back(renderChunk(toks, e.begin, e.end));
                }
            }
            if (!names.empty()) {
                os << ",\"persons\":[";
                for (size_t n = 0; n < names.size(); ++n) {
                    if (n > 0) os << ',';
                    os << escapeJson(names[n]);
                }
                os << "]";
            }

            os << "}";
        }
        os << "]}";
    }
    os << "]}\n";
}

// 逐空隙输出 "gap,score"（分号分隔），供 Python 端核对
void printLogits(const vector<vector<Token>>& sents, const ChunkOptions& opt) {
    cout << fixed << setprecision(6);
    for (const auto& toks : sents) {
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

// 跟读模式：逐块计时，结束后出报告
void runRead(const vector<vector<Token>>& sents, const ChunkOptions& opt) {
    vector<cr::ChunkView> views;
    for (const auto& toks : sents) {
        auto chunks = chunksFor(toks, opt);
        for (const auto& c : chunks) {
            int w = 0;
            for (size_t t = c.begin; t < c.end; ++t) {
                if (toks[t].kind == Token::Kind::word) ++w;
            }
            views.push_back({ renderChunk(toks, c.begin, c.end), w });
        }
    }

    if (views.empty()) {
        cerr << "没有可读的语块\n";
        return;
    }

    cr::enableAnsi();
    cr::ReadingSession session(views);
    cr::printSessionHeader(session);

    string input;
    if (!getline(cin, input)) return;
    if (!input.empty() && (input[0] == 'q' || input[0] == 'Q')) return;

    session.begin();
    while (!session.finished()) {
        cr::printCurrentChunk(session);
        if (!getline(cin, input)) { session.finish(); break; }
        if (!input.empty() && (input[0] == 'q' || input[0] == 'Q')) { session.finish(); break; }
        if (!session.next()) break;
    }

    cr::printReport(session);
}

// 词性标注结果：word/TAG
void printPos(const vector<vector<Token>>& sents) {
    for (const auto& toks : sents) {
        bool first = true;
        for (const auto& t : toks) {
            if (t.kind == Token::Kind::punctuation) continue;
            if (!first) cout << ' ';
            cout << t.text << '/' << posName(t.tag);
            first = false;
        }
        cout << '\n';
    }
}

// 语料统计：块长分布 + 词性分布
void runStats(const vector<vector<Token>>& sents, const ChunkOptions& opt, const string& title) {
    ChunkStats st;
    for (const auto& toks : sents) {
        accumulate(st, toks, chunksFor(toks, opt));
    }
    printStats(st, title);
}

// 人名识别结果
void printNer(const vector<vector<Token>>& sents) {
    int total = 0;
    for (const auto& toks : sents) {
        for (const auto& e : findPersons(toks, g_lex)) {
            ++total;
            cout << "PERSON  [";
            for (size_t i = e.begin; i < e.end; ++i) {
                if (i > e.begin) cout << ' ';
                cout << toks[i].text;
            }
            cout << "]  tokens " << e.begin << ".." << e.end << "\n";
        }
    }
    cout << "共 " << total << " 个人名\n";
}

} // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    _setmode(_fileno(stdout), _O_BINARY);
#endif

    string mode, path, outPath;
    bool forceRules = false;

    for (int i = 1; i < argc; ++i) {
        const string a = argv[i];
        if (a == "--rules") {
            forceRules = true;
        } else if (a == "-o" || a == "--out") {
            if (i + 1 < argc) outPath = argv[++i];
        } else if (a == "--json" || a == "--logits" || a == "--read" ||
                   a == "--pos" || a == "--stats" || a == "--ner") {
            mode = a;
            if (i + 1 < argc) path = argv[++i];
        } else if (a == "--test") {
            mode = a;
        }
    }

    if (mode == "--test") {
        return runTests();
    }

    if (mode.empty() || path.empty()) {
        cerr << kUsage;
        return 2;
    }

    ModelScorer model;
    ChunkOptions opt;

    // 词典 + 词性标注（失败不影响主流程）
    Lexicon lexicon;
    PosTagger tagger(lexicon);
    string lexErr;
    if (lexicon.load("data/lexicon.tsv", lexErr)) {
        g_tagger = &tagger;
        g_lex = &lexicon;
        cerr << "[词典] 已加载 " << lexicon.size() << " 个词条\n";
    } else {
        cerr << "[提示] " << lexErr << "，跳过词性标注\n";
    }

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
            cerr << "[模型] 已加载 149 维权重\n";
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

    // 每行先分词，再按句末标点切成句子
    const vector<vector<Token>> sents = collectSentences(lines);
    cerr << "[句子] 共 " << sents.size() << " 句\n";

    if (mode == "--json") {
        if (outPath.empty()) {
            writeJson(cout, sents, opt);
        } else {
            ofstream out(outPath, ios::binary);
            if (!out) {
                cerr << "写不了文件: " << outPath << "\n";
                return 2;
            }
            writeJson(out, sents, opt);
            cerr << "[输出] 已写入 " << outPath << "（UTF-8 无 BOM）\n";
        }
    } else if (mode == "--logits") {
        printLogits(sents, opt);
    } else if (mode == "--pos") {
        printPos(sents);
    } else if (mode == "--stats") {
        runStats(sents, opt, path);
    } else if (mode == "--ner") {
        printNer(sents);
    } else {
        runRead(sents, opt);
    }
    return 0;
}
