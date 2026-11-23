#include "text.h"

#include <cctype>

static size_t utf8_len(unsigned char c) {
    if (c < 0x80) return 1;
    if ((c & 0xE0) == 0xC0) return 2;
    if ((c & 0xF0) == 0xE0) return 3;
    if ((c & 0xF8) == 0xF0) return 4;
    return 1;
}

std::vector<Token> tokenize(const std::string& s) {
    std::vector<Token> out;
    size_t i = 0;
    size_t start = 0;
    bool inWord = false;

    auto flush = [&](size_t end) {
        if (inWord) {
            out.push_back({ Token::Kind::word, s.substr(start, end - start), start });
            inWord = false;
        }
        };

    while (i < s.size()) {
        unsigned char c = static_cast<unsigned char>(s[i]);

        if (c >= 0x80) {                        // 非 ASCII：整字一个 token
            flush(i);
            size_t len = utf8_len(c);
            if (i + len > s.size()) len = 1;
            out.push_back({ Token::Kind::nonascii, s.substr(i, len), i });
            i += len;
            continue;
        }

        if (std::isspace(c)) { flush(i); ++i; continue; }

        if (std::isalnum(c)) {
            if (!inWord) { start = i; inWord = true; }
            ++i;
            continue;
        }

        if (c == '\'' || c == '-') {
            bool nextIsAlpha = (i + 1 < s.size()) &&
                std::isalpha(static_cast<unsigned char>(s[i + 1]));
            if (inWord && nextIsAlpha) { ++i; continue; }
        }

        flush(i);
        out.push_back({ Token::Kind::punctuation, std::string(1, s[i]), i });
        ++i;
    }

    flush(s.size());
    return out;
}