#pragma once

#include <vector>

#include "dict.h"
#include "text.h"

// 词性标注器：词典优先，后缀兜底，再用上下文修正
class PosTagger {
public:
    explicit PosTagger(const Lexicon& lex) : lex_(lex) {}

    // 就地给 toks 的每个元素填 pos
    void tag(std::vector<Token>& toks) const;

private:
    const Lexicon& lex_;

    Pos tagOne(const std::vector<Token>& toks, size_t i) const;
};
