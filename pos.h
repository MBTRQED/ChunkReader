#pragma once

// 简化的词性标签集：只保留和"断句"有关的类别
enum class Pos {
    DET,     // 限定词：the / a / this
    ADJ,     // 形容词
    NOUN,    // 名词（含专有名词）
    VERB,    // 动词
    ADV,     // 副词
    PREP,    // 介词
    PRON,    // 代词
    CONJ,    // 连词（含从句引导词）
    AUX,     // 助动词 / 情态动词
    NUM,     // 数词
    PART,    // 小品词：to / not
    PUNCT,   // 标点
    UNK      // 未知
};

const char* posName(Pos p);

// 实词：名词 / 动词 / 形容词 / 副词
bool isContentWord(Pos p);
