#pragma once

#include <string>
#include <vector>

struct Token {
    enum class Kind { word, punctuation, nonascii };
    Kind kind;
    std::string text;
    size_t pos;
};
std::vector<Token> tokenize(const std::string& s);