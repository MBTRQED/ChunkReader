#pragma once

#include <string>
#include <vector>

#include "chunk.h"
#include "text.h"

// 语料统计：给报告"数据概览"章节用
struct ChunkStats {
    int sentences = 0;
    int chunks = 0;
    int words = 0;

    int minChunk = 0;
    int maxChunk = 0;
    double avgChunk = 0.0;

    // 块长直方图：下标 0..9 表示 1..10 词，下标 10 表示 11 词以上
    int hist[11] = { 0 };

    // 词性分布：下标是 Pos 的枚举值
    int posCount[13] = { 0 };
};

// 处理一句话，把统计累加进去（chunks 由调用方算好，便于先做人名合并）
void accumulate(ChunkStats& st, const std::vector<Token>& toks,
                const std::vector<Chunk>& chunks);

// 打印统计表
void printStats(const ChunkStats& st, const std::string& title);
