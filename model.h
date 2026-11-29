#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include "text.h"

// 线性边界模型：加载文本权重，按 136 维特征打分。
// 特征定义见 docs/model-contract.md，必须与 ml/features.py 逐位一致。
class ModelScorer {
public:
    static constexpr int kDim = 136;

    bool loadWeights(const std::string& path, std::string& err);
    bool loadFunctionWords(const std::string& path, std::string& err);

    bool ready() const { return !w_.empty() && fw_.size() == 50; }
    int dim() const { return static_cast<int>(w_.size()); }

    // 返回第 gap 个空隙的 logit（gap 左侧是 toks[gap]）
    double score(const std::vector<Token>& toks, size_t gap) const;

private:
    std::vector<double> w_;
    double bias_ = 0.0;
    std::unordered_map<std::string, int> fw_;
};
