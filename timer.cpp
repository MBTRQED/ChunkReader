#include "timer.h"

using namespace std;

namespace cr {

// ------------------------------------------------------------------ Timer
void Timer::start() {
    if (state_ == TimerState::Running) return;
    runStart_ = Clock::now();
    acc_ = 0.0;
    state_ = TimerState::Running;
}

void Timer::pause() {
    if (state_ != TimerState::Running) return;
    acc_ += chrono::duration<double>(Clock::now() - runStart_).count();
    state_ = TimerState::Paused;
}

void Timer::resume() {
    if (state_ != TimerState::Paused) return;
    runStart_ = Clock::now();
    state_ = TimerState::Running;
}

void Timer::stop() {
    if (state_ == TimerState::Running) {
        acc_ += chrono::duration<double>(Clock::now() - runStart_).count();
    }
    state_ = TimerState::Finished;
}

void Timer::reset() {
    acc_ = 0.0;
    state_ = TimerState::Idle;
}

double Timer::elapsedSeconds() const {
    if (state_ == TimerState::Running) {
        return acc_ + chrono::duration<double>(Clock::now() - runStart_).count();
    }
    return acc_;
}

// ------------------------------------------------------------------ Session
ReadingSession::ReadingSession(vector<ChunkView> chunks)
    : chunks_(std::move(chunks)) {}

void ReadingSession::begin() {
    if (chunks_.empty()) {
        finished_ = true;
        return;
    }
    index_ = 0;
    finished_ = false;
    lastMark_ = 0.0;
    chunkSeconds_.clear();
    timer_.start();
}

const ChunkView& ReadingSession::current() const {
    static const ChunkView kEmpty{};
    if (index_ >= chunks_.size()) return kEmpty;
    return chunks_[index_];
}

bool ReadingSession::next() {
    if (finished_ || chunks_.empty()) return false;

    const double now = timer_.elapsedSeconds();
    chunkSeconds_.push_back(now - lastMark_);
    lastMark_ = now;
    ++index_;

    if (index_ >= chunks_.size()) {
        timer_.stop();
        finished_ = true;
        return false;
    }
    return true;
}

void ReadingSession::finish() {
    if (finished_) return;
    const double now = timer_.elapsedSeconds();
    chunkSeconds_.push_back(now - lastMark_);
    lastMark_ = now;
    index_ = chunks_.size();
    timer_.stop();
    finished_ = true;
}

void ReadingSession::abort() {
    timer_.stop();
    finished_ = true;
}

int ReadingSession::totalWords() const {
    int n = 0;
    for (const auto& c : chunks_) n += c.words;
    return n;
}

int ReadingSession::readWords() const {
    int n = 0;
    const size_t upto = chunkSeconds_.size() < chunks_.size() ? chunkSeconds_.size() : chunks_.size();
    for (size_t i = 0; i < upto; ++i) n += chunks_[i].words;
    return n;
}

double ReadingSession::wpm() const {
    const double sec = timer_.elapsedSeconds();
    if (sec < 0.1) return 0.0;
    return readWords() * 60.0 / sec;
}

} // namespace cr
