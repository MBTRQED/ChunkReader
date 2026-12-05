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

    // 词典里有没有这个词（用于判断"未登录大写词"）
    bool has(const std::string& word) const;

    // 是否专有名词（UPOS 为 PROPN），用于人名识别
    bool isProper(const std::string& word) const;

    size_t size() const { return map_.size(); }

private:
    std::unordered_map<std::string, Pos> map_;
    std::unordered_map<std::string, bool> proper_;
};

// 词典查不到时，用后缀猜一个词性（准确率有限，但比 UNK 好）
Pos guessBySuffix(const std::string& word);
