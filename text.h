#pragma once

#include <string>
#include <vector>

#include "pos.h"

struct Token {
    enum class Kind { word, punctuation, nonascii };
    Kind kind;
    std::string text;
    size_t pos;              // 在原串中的起始字节位置
    Pos tag = Pos::UNK;      // 词性（由 PosTagger 填充）
};
std::vector<Token> tokenize(const std::string& s);