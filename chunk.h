#pragma once

#include <string>
#include <vector>

#include "text.h"

class ModelScorer;

// 一个语块：token 区间 [begin, end)
struct Chunk {
    size_t begin;
    size_t end;
    double score;      // 内部边界分数之和，仅用于调试
};

struct ChunkOptions {
    int minWords = 2;      // 每块至少几个词
    int maxWords = 9;      // 每块最多几个词
    double breakCost = 1.5;          // 断一次的代价
    const ModelScorer* model = nullptr;  // 非空则用模型打分，否则用规则
};

// 给第 gap 个空隙打分（gap 左侧是 toks[gap]）
double scoreGap(const std::vector<Token>& toks, size_t gap);

// 把一个句子切成若干语块（内部用动态规划）
std::vector<Chunk> splitSentence(const std::vector<Token>& toks,
                                 const ChunkOptions& opt = ChunkOptions());

// 把 [begin, end) 的 token 拼回文本：标点紧贴前一个词
std::string renderChunk(const std::vector<Token>& toks, size_t begin, size_t end);
