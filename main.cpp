#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#endif

#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "text.h"

using namespace std;

namespace {

// JSON 字符串转义：处理 " \ 换行 制表符 及控制字符；UTF-8 多字节原样透传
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
                    std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out += ch;
                }
        }
    }
    out += '"';
    return out;
}

// 临时版：一行 = 一个句子 = 一个语块（Day 11 换成真正的切块）
void printJson(const vector<string>& lines) {
    cout << "{\"sentences\":[";
    for (size_t i = 0; i < lines.size(); ++i) {
        if (i > 0) cout << ',';

        auto toks = tokenize(lines[i]);
        int words = 0;
        for (auto& t : toks) {
            if (t.kind == Token::Kind::word) ++words;
        }

        cout << "{\"chunks\":[{";
        cout << "\"text\":"  << escapeJson(lines[i]) << ",";
        cout << "\"words\":" << words;
        cout << "}]}";
    }
    cout << "]}" << endl;
}

} // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    _setmode(_fileno(stdout), _O_BINARY);
#endif

    if (argc < 3 || string(argv[1]) != "--json") {
        cerr << "用法: ChunkReader --json <文件>" << endl;
        return 2;
    }

    ifstream in(argv[2], ios::binary);
    if (!in) {
        cerr << "打不开文件: " << argv[2] << endl;
        return 2;
    }

    vector<string> lines;
    string line;
    bool first = true;
    while (getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();

        // 文件开头 UTF-8 BOM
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
        cerr << "文件是空的" << endl;
        return 3;
    }

    printJson(lines);
    return 0;
}
