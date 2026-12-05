#include "report.h"

#include <algorithm>
#include <cstdio>
#include <iostream>

#ifdef _WIN32
#include <windows.h>
#endif

using namespace std;

namespace cr {

namespace {

const char* kReset = "\033[0m";
const char* kBold = "\033[1m";
const char* kDim = "\033[2m";
const char* kCyan = "\033[36m";
const char* kGreen = "\033[32m";

// 把秒数格式化成 12.3s
string sec(double s) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%.1fs", s);
    return buf;
}

// 按显示宽度粗略截断（ASCII 场景足够）
string clip(const string& s, size_t maxChars) {
    if (s.size() <= maxChars) return s;
    return s.substr(0, maxChars) + "...";
}

} // namespace

void enableAnsi() {
#ifdef _WIN32
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD mode = 0;
    if (!GetConsoleMode(h, &mode)) return;
    SetConsoleMode(h, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
#endif
}

void printSessionHeader(const ReadingSession& session) {
    cout << kBold << "=== 跟读模式 ===" << kReset << "\n";
    cout << "共 " << session.size() << " 个语块， " << session.totalWords() << " 词\n";
    cout << kDim << "按 Enter 开始；每读完一块再按一次 Enter；输入 q 提前结束"
         << kReset << "\n\n";
}

void printCurrentChunk(const ReadingSession& session) {
    const ChunkView& c = session.current();
    cout << kCyan << "[" << (session.index() + 1) << "/" << session.size() << "]" << kReset
         << " " << kBold << c.text << kReset << "\n";
}

void printReport(const ReadingSession& session) {
    const double total = session.timer().elapsedSeconds();
    const int words = session.readWords();
    const double wpm = session.wpm();

    cout << "\n" << kBold << "=== 阅读报告 ===" << kReset << "\n";

    char line[256];
    snprintf(line, sizeof(line), "语块 %zu | 词数 %d | 有效时长 %s | 语速 %s%.0f WPM%s\n",
             session.chunkSeconds().size(), words, sec(total).c_str(),
             kGreen, wpm, kReset);
    cout << line;

    const auto& chunks = session.chunks();
    const auto& secs = session.chunkSeconds();
    if (secs.empty()) return;

    cout << "\n" << kDim << "逐块用时：" << kReset << "\n";

    double slowest = -1.0;
    size_t slowestIdx = 0;

    for (size_t i = 0; i < secs.size(); ++i) {
        const string text = i < chunks.size() ? clip(chunks[i].text, 46) : "";
        char row[320];
        snprintf(row, sizeof(row), "  #%-2zu %6s  %2d 词  %s\n",
                 i + 1, sec(secs[i]).c_str(),
                 i < chunks.size() ? chunks[i].words : 0, text.c_str());
        cout << row;

        if (secs[i] > slowest) {
            slowest = secs[i];
            slowestIdx = i;
        }
    }

    if (!secs.empty()) {
        double sum = 0.0;
        for (double s : secs) sum += s;
        char tail[256];
        snprintf(tail, sizeof(tail), "\n平均每块 %.1fs，最慢 #%zu（%.1fs）\n",
                 sum / static_cast<double>(secs.size()), slowestIdx + 1, slowest);
        cout << tail;
    }
}

} // namespace cr
