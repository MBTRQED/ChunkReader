#include <chrono>
#include <cmath>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#include "chunk.h"
#include "dict.h"
#include "model.h"
#include "ner.h"
#include "tagger.h"
#include "text.h"
#include "timer.h"

using namespace std;

namespace {

int g_total = 0;
int g_failed = 0;
int g_before = 0;

#define CHECK(cond) do {                                             \
    ++g_total;                                                       \
    if (!(cond)) {                                                   \
        ++g_failed;                                                  \
        cout << "\n    FAIL 行" << __LINE__ << ": " #cond;           \
    }                                                                \
} while (0)

#define CHECK_EQ(a, b) do {                                          \
    ++g_total;                                                       \
    auto va = (a);                                                   \
    auto vb = (b);                                                   \
    if (!(va == vb)) {                                               \
        ++g_failed;                                                  \
        cout << "\n    FAIL 行" << __LINE__ << ": " #a " == " #b;    \
    }                                                                \
} while (0)

#define CHECK_NEAR(a, b, eps) do {                                   \
    ++g_total;                                                       \
    const double va = (a);                                           \
    const double vb = (b);                                           \
    if (fabs(va - vb) > (eps)) {                                     \
        ++g_failed;                                                  \
        cout << "\n    FAIL 行" << __LINE__ << ": " << va            \
             << " vs " << vb;                                        \
    }                                                                \
} while (0)

void run(const char* name, void (*fn)()) {
    g_before = g_failed;
    cout << "[" << name << "] ";
    fn();
    cout << (g_failed > g_before ? "FAIL" : "OK") << "\n";
}

// ---------------------------------------------------------------- 分词
void test_tokenize_basic() {
    auto toks = tokenize("Hello, world!");
    CHECK_EQ(toks.size(), 4u);
    CHECK_EQ(toks[0].text, string("Hello"));
    CHECK(toks[1].kind == Token::Kind::punctuation);
    CHECK_EQ(toks[2].text, string("world"));
    CHECK(toks[3].kind == Token::Kind::punctuation);
}

void test_tokenize_apostrophe() {
    auto toks = tokenize("don't stop");
    CHECK_EQ(toks.size(), 2u);
    CHECK_EQ(toks[0].text, string("don't"));
    CHECK_EQ(toks[1].text, string("stop"));
}

void test_tokenize_hyphen() {
    auto toks = tokenize("well-known");
    CHECK_EQ(toks.size(), 1u);
    CHECK_EQ(toks[0].text, string("well-known"));
}

void test_tokenize_double_space() {
    auto toks = tokenize("a  b");
    CHECK_EQ(toks.size(), 2u);
    CHECK_EQ(toks[0].text, string("a"));
    CHECK_EQ(toks[1].text, string("b"));
}

void test_tokenize_spaces_only() {
    auto toks = tokenize("     ");
    CHECK_EQ(toks.size(), 0u);
}

void test_tokenize_empty() {
    auto toks = tokenize("");
    CHECK_EQ(toks.size(), 0u);
}

void test_tokenize_chinese() {
    // 「中文。」三个字符，每个都是 nonascii（标点也是全角）
    auto toks = tokenize("中文。");
    CHECK_EQ(toks.size(), 3u);
    CHECK(toks[0].kind == Token::Kind::nonascii);
    CHECK(toks[2].kind == Token::Kind::nonascii);
}

void test_tokenize_sentence_end() {
    auto toks = tokenize("End.");
    CHECK_EQ(toks.size(), 2u);
    CHECK_EQ(toks[0].text, string("End"));
    CHECK(toks[1].kind == Token::Kind::punctuation);
}

// ---------------------------------------------------------------- 拼接
void test_render_comma() {
    auto toks = tokenize("escape,");
    CHECK_EQ(renderChunk(toks, 0, toks.size()), string("escape,"));
}

void test_render_period() {
    auto toks = tokenize("loud.");
    CHECK_EQ(renderChunk(toks, 0, toks.size()), string("loud."));
}

void test_render_hyphen() {
    auto toks = tokenize("well-known");
    CHECK_EQ(renderChunk(toks, 0, toks.size()), string("well-known"));
}

void test_render_brackets() {
    auto toks = tokenize("( a )");
    CHECK_EQ(renderChunk(toks, 0, toks.size()), string("( a )"));
}

// ---------------------------------------------------------------- 断句
void test_sentences_basic() {
    auto toks = tokenize("One. Two! Three?");
    auto sents = splitSentences(toks);
    CHECK_EQ(sents.size(), 3u);
    if (sents.size() == 3) {
        CHECK_EQ(sents[0].back().text, string("."));
        CHECK_EQ(sents[1].back().text, string("!"));
        CHECK_EQ(sents[2].back().text, string("?"));
    }
}

void test_sentences_semicolon_colon() {
    auto toks = tokenize("One; two: three.");
    auto sents = splitSentences(toks);
    CHECK_EQ(sents.size(), 3u);
}
void test_number_colon() {
    auto toks = tokenize("Meet at 12:30. Then go.");
    mergeNumberColons(toks);
    auto sents = splitSentences(toks);
    CHECK_EQ(sents.size(), 2u);
    // 12:30 应该合成一个词
    bool found = false;
    for (const auto& tk : sents[0]) if (tk.text == string("12:30")) found = true;
    CHECK(found);
}

void test_nested_quotes() {
    auto toks = tokenize("He said \"she said 'hi'.\" Then");
    mergeQuotes(toks);
    for (const auto& t : toks) {
        CHECK(!(t.text == "\"" || t.text == "'"));
    }
}
void test_merge_quotes() {
    auto toks = tokenize("He said \"Go.\" Then");
    mergeQuotes(toks);
    for (const auto& t : toks) {
        CHECK(!(t.kind == Token::Kind::punctuation && t.text == "\""));
    }
}
void test_sentences_quote() {
    auto toks = tokenize("He said \"Go.\" Then left.");
    auto sents = splitSentences(toks);
    CHECK_EQ(sents.size(), 2u);
}

void test_sentences_no_terminal() {
    auto toks = tokenize("No full stop here");
    auto sents = splitSentences(toks);
    CHECK_EQ(sents.size(), 1u);
}

void test_sentences_empty() {
    vector<Token> toks;
    auto sents = splitSentences(toks);
    CHECK_EQ(sents.size(), 0u);
}

void test_sentences_abbreviation() {
    auto toks = tokenize("Dr. Smith went home. He left.");
    mergeAbbreviations(toks);
    auto sents = splitSentences(toks);
    CHECK_EQ(sents.size(), 2u);
}

void test_merge_abbreviation() {
    auto toks = tokenize("Dr. Smith");
    mergeAbbreviations(toks);
    CHECK_EQ(toks.size(), 2u);
    if (toks.size() == 2) CHECK_EQ(toks[0].text, string("Dr."));
}

// ---------------------------------------------------------------- 切块
ChunkOptions ruleOptions() {
    ChunkOptions opt;
    opt.model = nullptr;      // 固定用规则，结果稳定
    opt.breakCost = 1.5;
    return opt;
}

int wordsIn(const vector<Token>& toks, const Chunk& c) {
    int n = 0;
    for (size_t i = c.begin; i < c.end; ++i) {
        if (toks[i].kind == Token::Kind::word) ++n;
    }
    return n;
}

void test_chunk_short_sentence() {
    auto toks = tokenize("The world");
    auto chunks = splitSentence(toks, ruleOptions());
    CHECK_EQ(chunks.size(), 1u);
}

void test_chunk_relative_clause() {
    auto toks = tokenize("The book that you lent me");
    auto chunks = splitSentence(toks, ruleOptions());

    CHECK_EQ(chunks.size(), 2u);
    if (chunks.size() == 2) {
        CHECK_EQ(toks[chunks[0].end - 1].text, string("book"));
        CHECK_EQ(toks[chunks[1].begin].text, string("that"));
    }
}

void test_chunk_long_sentence() {
    auto toks = tokenize("a b c d e f g h i j k l");
    auto chunks = splitSentence(toks, ruleOptions());
    CHECK(chunks.size() >= 2u);
}

void test_chunk_length_bounds() {
    auto toks = tokenize("alpha beta gamma delta epsilon zeta eta theta iota kappa lambda mu nu");
    ChunkOptions opt = ruleOptions();
    auto chunks = splitSentence(toks, opt);

    CHECK(!chunks.empty());
    for (const auto& c : chunks) {
        const int w = wordsIn(toks, c);
        CHECK(w <= opt.maxWords);
        if (chunks.size() > 1) CHECK(w >= opt.minWords);
    }
}

void test_chunk_punct_only() {
    auto toks = tokenize("...");
    auto chunks = splitSentence(toks, ruleOptions());
    CHECK_EQ(chunks.size(), 0u);
}

void test_chunk_empty() {
    vector<Token> toks;
    auto chunks = splitSentence(toks, ruleOptions());
    CHECK_EQ(chunks.size(), 0u);
}

// ---------------------------------------------------------------- 计时
void test_timer_idle() {
    cr::Timer t;
    CHECK(t.state() == cr::TimerState::Idle);
    CHECK_NEAR(t.elapsedSeconds(), 0.0, 0.01);
}

void test_timer_start() {
    cr::Timer t;
    t.start();
    CHECK(t.state() == cr::TimerState::Running);
    CHECK(t.elapsedSeconds() < 0.1);
    t.stop();
}

void test_timer_elapsed() {
    cr::Timer t;
    t.start();
    this_thread::sleep_for(chrono::milliseconds(200));
    const double e = t.elapsedSeconds();
    CHECK(e > 0.15 && e < 0.60);
    t.stop();
}

void test_timer_pause() {
    cr::Timer t;
    t.start();
    this_thread::sleep_for(chrono::milliseconds(100));
    t.pause();
    const double e1 = t.elapsedSeconds();
    this_thread::sleep_for(chrono::milliseconds(150));
    const double e2 = t.elapsedSeconds();
    CHECK_NEAR(e1, e2, 0.02);      // 暂停后不再增长
    t.stop();
}

// ---------------------------------------------------------------- 模型
void test_model_load() {
    ModelScorer m;
    string err;

    if (!m.loadWeights("models/gap_model.txt", err)) {
        cout << "\n    SKIP: " << err;
        return;
    }
    CHECK(m.dim() == ModelScorer::kDim);

    if (!m.loadFunctionWords("data/function_words.txt", err)) {
        cout << "\n    SKIP: " << err;
        return;
    }
    CHECK(m.ready());
}

void test_model_score_sign() {
    ModelScorer m;
    string err;
    if (!m.loadWeights("models/gap_model.txt", err)) return;
    if (!m.loadFunctionWords("data/function_words.txt", err)) return;

    // "The book that you lent me"：that 前的 logit 应明显高于 The 后
    auto toks = tokenize("The book that you lent me");
    const double gap0 = m.score(toks, 0);    // The | book
    const double gap1 = m.score(toks, 1);    // book | that
    CHECK(gap1 > gap0);
}

// ---------------------------------------------------------------- 人名
Lexicon& sharedLexicon() {
    static Lexicon lex;
    static bool loaded = false;
    if (!loaded) {
        string err;
        lex.load("data/lexicon.tsv", err);
        loaded = true;
    }
    return lex;
}

void test_ner_title() {
    auto toks = tokenize("Mr. Smith went home.");
    mergeAbbreviations(toks);
    auto ents = findPersons(toks, &sharedLexicon());
    CHECK_EQ(ents.size(), 1u);
    if (!ents.empty()) {
        CHECK_EQ(ents[0].begin, 0u);
        CHECK_EQ(ents[0].end, 2u);
    }
}

void test_ner_two_words() {
    auto toks = tokenize("I met John Smith yesterday.");
    auto ents = findPersons(toks, &sharedLexicon());
    CHECK_EQ(ents.size(), 1u);
}

void test_ner_none() {
    auto toks = tokenize("The book was good.");
    auto ents = findPersons(toks, &sharedLexicon());
    CHECK_EQ(ents.size(), 0u);
}

void test_ner_no_split_inside_name() {
    auto toks = tokenize("I met John Smith yesterday.");
    ChunkOptions opt;
    opt.model = nullptr;
    auto chunks = splitSentence(toks, opt);
    auto ents = findPersons(toks, &sharedLexicon());
    auto snapped = snapAcrossEntities(chunks, ents, opt.minWords, toks);
    // 名字内部的边界必须消失
    for (const auto& c : snapped) {
        for (const auto& e : ents) {
            CHECK(!(c.end > e.begin && c.end < e.end));
        }
    }
}
// ---------------------------------------------------------------- 词性
void test_pos_tagging() {
    Lexicon lex;
    string err;
    if (!lex.load("data/lexicon.tsv", err)) {
        cout << "\n    SKIP: " << err;
        return;
    }

    PosTagger tagger(lex);
    auto toks = tokenize("The book is on the table");
    tagger.tag(toks);

    CHECK_EQ(toks.size(), 6u);
    CHECK(toks[0].tag == Pos::DET);
    CHECK(toks[1].tag == Pos::NOUN);
    CHECK(toks[2].tag == Pos::AUX);
    CHECK(toks[3].tag == Pos::PREP);
    CHECK(toks[5].tag == Pos::NOUN);
}

void test_pos_suffix() {
    CHECK(guessBySuffix("happiness") == Pos::NOUN);
    CHECK(guessBySuffix("careful") == Pos::ADJ);
    CHECK(guessBySuffix("quickly") == Pos::ADV);
    CHECK(guessBySuffix("zzzz") == Pos::UNK);
}

void test_pos_punct() {
    static Lexicon emptyLex;             // 空词典，只验证标点分支
    PosTagger dummy(emptyLex);
    auto toks = tokenize("Hello, world!");
    dummy.tag(toks);
    CHECK(toks[1].tag == Pos::PUNCT);
    CHECK(toks[3].tag == Pos::PUNCT);
}

} // namespace

int runTests() {
    cout << "=== 单元测试 ===\n";

    run("tokenize 基本切分", test_tokenize_basic);
    run("tokenize 撇号", test_tokenize_apostrophe);
    run("tokenize 连字符", test_tokenize_hyphen);
    run("tokenize 双空格", test_tokenize_double_space);
    run("tokenize 全空格", test_tokenize_spaces_only);
    run("tokenize 空串", test_tokenize_empty);
    run("tokenize 中文", test_tokenize_chinese);
    run("tokenize 句末标点", test_tokenize_sentence_end);

    run("render 逗号", test_render_comma);
    run("render 句号", test_render_period);
    run("render 连字符", test_render_hyphen);
    run("render 括号", test_render_brackets);

    run("sentences 基本断句", test_sentences_basic);
    run("数字冒号", test_number_colon);
    run("嵌套引号", test_nested_quotes);
    run("引号合并", test_merge_quotes);
    run("sentences 分号冒号", test_sentences_semicolon_colon);
    run("sentences 引号收尾", test_sentences_quote);
    run("sentences 无句末标点", test_sentences_no_terminal);
    run("sentences 空输入", test_sentences_empty);
    run("sentences 缩写", test_sentences_abbreviation);
    run("缩写合并", test_merge_abbreviation);

    run("chunk 短句", test_chunk_short_sentence);
    run("chunk 定语从句", test_chunk_relative_clause);
    run("chunk 长句", test_chunk_long_sentence);
    run("chunk 长度约束", test_chunk_length_bounds);
    run("chunk 纯标点", test_chunk_punct_only);
    run("chunk 空输入", test_chunk_empty);

    run("timer 初始状态", test_timer_idle);
    run("timer 开始", test_timer_start);
    run("timer 计时", test_timer_elapsed);
    run("timer 暂停", test_timer_pause);

    run("model 加载", test_model_load);
    run("model 打分方向", test_model_score_sign);

    run("ner 称谓+名字", test_ner_title);
    run("ner 两词人名", test_ner_two_words);
    run("ner 无人名", test_ner_none);
    run("ner 不在人名内切", test_ner_no_split_inside_name);

    run("pos 基本标注", test_pos_tagging);
    run("pos 后缀猜测", test_pos_suffix);
    run("pos 标点", test_pos_punct);

    cout << "\n";
    if (g_failed == 0) {
        cout << "全部通过 " << g_total << " 项检查\n";
        return 0;
    }
    cout << "失败 " << g_failed << " / " << g_total << " 项检查\n";
    return 1;
}
