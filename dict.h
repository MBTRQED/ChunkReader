#pragma once

#include <string>
#include <unordered_map>

#include "pos.h"

// 词典：word -> 词性
class Lexicon {
public:
    // 读 TSV：每行 "word<TAB>UD-POS"
    bool load(const std::string& path, std::string& err);

    // 查不到返回 Pos::UNK
    Pos lookup(const std::string& word) const;

    size_t size() const { return map_.size(); }

private:
    std::unordered_map<std::string, Pos> map_;
};

// 词典查不到时，用后缀猜一个词性（准确率有限，但比 UNK 好）
Pos guessBySuffix(const std::string& word);
