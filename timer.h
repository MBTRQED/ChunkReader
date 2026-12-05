#pragma once

#include <chrono>
#include <string>
#include <vector>

namespace cr {

enum class TimerState { Idle, Running, Paused, Finished };

// 统计"有效阅读时长"：暂停期间不计时
class Timer {
public:
    void start();
    void pause();
    void resume();
    void stop();
    void reset();

    TimerState state() const { return state_; }
    bool running() const { return state_ == TimerState::Running; }

    // 已累计的有效秒数（运行中会包含当前这一段）
    double elapsedSeconds() const;

private:
    using Clock = std::chrono::steady_clock;
    Clock::time_point runStart_{};
    double acc_ = 0.0;
    TimerState state_ = TimerState::Idle;
};

// 一个待读的语块
struct ChunkView {
    std::string text;
    int words = 0;
};

// 一次跟读练习
class ReadingSession {
public:
    explicit ReadingSession(std::vector<ChunkView> chunks);

    void begin();
    bool next();          // 记录当前块用时并前进；返回 false 表示已结束
    void finish();        // 中途结束（当前块按已用时间记）
    void abort();

    bool finished() const { return finished_; }
    size_t index() const { return index_; }
    size_t size() const { return chunks_.size(); }

    const ChunkView& current() const;
    const std::vector<ChunkView>& chunks() const { return chunks_; }
    const std::vector<double>& chunkSeconds() const { return chunkSeconds_; }

    int totalWords() const;
    int readWords() const;        // 已完成块的词数
    double wpm() const;           // 已读词数 / 有效分钟

    const Timer& timer() const { return timer_; }

private:
    std::vector<ChunkView> chunks_;
    std::vector<double> chunkSeconds_;
    size_t index_ = 0;
    bool finished_ = false;
    double lastMark_ = 0.0;       // 上一块结束时的累计时间
    Timer timer_;
};

} // namespace cr
