#include "base/Logger.h"
#include "base/CurrentThread.h"
#include "base/Timestamp.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>

namespace ysnet::base {

// 日志级别名称表
const char *LogLevelName[static_cast<int>(Logger::LogLevel::NUM_LOG_LEVELS)] = {
    "[DEBUG]", "[INFO ]", "[WARN ]", "[ERROR]", "[FATAL]",
};

// 默认输出到标准输出
void defaultOutput(const char *msg, size_t len) {
  std::fwrite(msg, 1, len, stdout);
}

// 默认刷新标准输出
void defaultFlush() { std::fflush(stdout); }

Logger::LogLevel g_logLevel = Logger::LogLevel::INFO;
Logger::OutputFunc g_output = defaultOutput;
Logger::FlushFunc g_flush = defaultFlush;

Logger::Logger(SourceFile file, int line, LogLevel level)
    : level_(level), file_(file), line_(line) {
  // 1. 拼装 [时间]
  std::string timeStr = Timestamp::now().toString();
  buffer_.append("[", 1);
  buffer_.append(timeStr.data(), timeStr.size());
  buffer_.append("]", 1);

  // 2. 拼装 [日志级别]
  const char *lvlStr = LogLevelName[static_cast<int>(level_)];
  buffer_.append(lvlStr, strlen(lvlStr));

  // 3. 拼装 [线程ID]
  buffer_.append("[", 1);
  char tidBuf[32];
  int tidLen =
      std::snprintf(tidBuf, sizeof(tidBuf), "%d", CurrentThread::tid());
  buffer_.append(tidBuf, static_cast<size_t>(tidLen));
  buffer_.append("]", 1);

  // 4. 拼装 [源码位置]
  buffer_.append("[", 1);
  buffer_.append(file_.data_, static_cast<size_t>(file_.size_));
  char lineBuf[16];
  int lineLen = std::snprintf(lineBuf, sizeof(lineBuf), ":%d] ", line_);
  buffer_.append(lineBuf, static_cast<size_t>(lineLen));
}

Logger::~Logger() {
  // 追加换行符
  buffer_.append("\n", 1);

  // 调用当前的输出终端函数写出
  g_output(buffer_.data(), static_cast<size_t>(buffer_.length()));

  // 若是致命错误，先刷新缓冲区，随后立即 abort() 终止进程
  if (level_ == LogLevel::FATAL) {
    g_flush();
    std::abort();
  }
}

void Logger::format(const char *fmt, ...) {
  va_list args;
  va_start(args, fmt);
  // 直接向缓冲区未使用的内存中格式化
  int len = std::vsnprintf(buffer_.current(),
                           static_cast<size_t>(buffer_.avail()), fmt, args);
  va_end(args);

  if (len > 0) {
    buffer_.add(static_cast<size_t>(len));
  }
}

void Logger::setLogLevel(LogLevel level) { g_logLevel = level; }

void Logger::setOutput(OutputFunc out) { g_output = out; }

void Logger::setFlush(FlushFunc flush) { g_flush = flush; }

} // namespace ysnet::base