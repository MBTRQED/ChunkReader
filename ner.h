#pragma once

#include <string>
#include <vector>

#include "chunk.h"
#include "dict.h"
#include "text.h"

enum class EntityType {
    Person
};

// 一个实体：token 区间 [begin, end)
struct Entity {
    size_t begin;
    size_t end;
    EntityType type;
};

// 基于规则的人名识别：
//   1) 称谓 + 大写词：Mr. Smith / Dr. Lee
//   2) 句中连续的大写未登录词：met John Smith
std::vector<Entity> findPersons(const std::vector<Token>& toks, const Lexicon* lex);

// 把"落在实体内部的切块边界"挪到实体起点/终点，避免 John | Smith
// 优先挪到实体起点（保持左侧不太短），否则挪到终点
std::vector<Chunk> snapAcrossEntities(const std::vector<Chunk>& chunks,
                                      const std::vector<Entity>& ents,
                                      int minWords,
                                      const std::vector<Token>& toks);
