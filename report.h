#pragma once

#include <string>

#include "timer.h"

namespace cr {

// 打开 Windows 控制台的 ANSI 转义支持（其它平台是空操作）
void enableAnsi();

// 开场：标题 + 操作说明
void printSessionHeader(const ReadingSession& session);

// 当前这一块：[3/7] 文本
void printCurrentChunk(const ReadingSession& session);

// 结束报告：总览 + 逐块用时表
void printReport(const ReadingSession& session);

} // namespace cr
