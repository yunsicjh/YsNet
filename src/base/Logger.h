#pragma once

#include "base/FixedBuffer.h"
#include <cstring>
#include <functional>

namespace ysnet::base {

class Logger {
public:
  enum class LogLevel {
    DEBUG,
    INFO,
    WARN,
    ERROR,
    FATAL,
    NUM_LOG_LEVELS,
  };

  // 辅助类：编译期/运行期截取文件名（去掉冗长路径，保留 basename）
  class SourceFile {
  public:
    template <int N>
    SourceFile(const char (&arr)[N]) : data_(arr), size_(N - 1) {
      const char *slash = strrchr(data_, '/');
      if (slash) {
        data_ = slash + 1;
        size_ -= static_cast<int>(data_ - arr);
      }
    }

    explicit SourceFile(const char *filename) : data_(filename) {
      const char *slash = strrchr(filename, '/');
      if (slash) {
        data_ = slash + 1;
      }
      size_ = static_cast<int>(strlen(data_));
    }

    const char *data_;
    int size_;
  };

  // 构造函数：负责拼装日志头 [时间][级别][TID][文件名:行号]
  Logger(SourceFile file, int line, LogLevel level);

  // 析构函数：向输出端追加 '\n' 并写出整行，若是 FATAL 则立即 abort()
  ~Logger();

  // 格式化输出消息内容
  void format(const char *fmt, ...);

  // 日志级别控制
  static LogLevel logLevel();
  static void setLogLevel(LogLevel level);

  // 输出与刷新回调重定向（默认为输出到 stdout）
  using OutputFunc = std::function<void(const char *msg, size_t len)>;
  using FlushFunc = std::function<void()>;
  static void setOutput(OutputFunc);
  static void setFlush(FlushFunc);

private:
  FixedBuffer<kSmallBuffer> buffer_;
  LogLevel level_;
  SourceFile file_;
  int line_;
};

inline Logger::LogLevel Logger::logLevel() {
  extern Logger::LogLevel g_logLevel;
  return g_logLevel;
}

} // namespace ysnet::base

// ==========================================
// 采用 do { ... } while (0) 武装的工业级宏
// ==========================================

#define LOG_DEBUG(fmt, ...)                                                    \
  do {                                                                         \
    if (ysnet::base::Logger::logLevel() <=                                     \
        ysnet::base::Logger::LogLevel::DEBUG) {                                \
      ysnet::base::Logger(ysnet::base::Logger::SourceFile(__FILE__), __LINE__, \
                          ysnet::base::Logger::LogLevel::DEBUG)                \
          .format(fmt, ##__VA_ARGS__);                                         \
    }                                                                          \
  } while (0)

#define LOG_INFO(fmt, ...)                                                     \
  do {                                                                         \
    if (ysnet::base::Logger::logLevel() <=                                     \
        ysnet::base::Logger::LogLevel::INFO) {                                 \
      ysnet::base::Logger(ysnet::base::Logger::SourceFile(__FILE__), __LINE__, \
                          ysnet::base::Logger::LogLevel::INFO)                 \
          .format(fmt, ##__VA_ARGS__);                                         \
    }                                                                          \
  } while (0)

#define LOG_WARN(fmt, ...)                                                     \
  do {                                                                         \
    if (ysnet::base::Logger::logLevel() <=                                     \
        ysnet::base::Logger::LogLevel::WARN) {                                 \
      ysnet::base::Logger(ysnet::base::Logger::SourceFile(__FILE__), __LINE__, \
                          ysnet::base::Logger::LogLevel::WARN)                 \
          .format(fmt, ##__VA_ARGS__);                                         \
    }                                                                          \
  } while (0)

#define LOG_ERROR(fmt, ...)                                                    \
  do {                                                                         \
    if (ysnet::base::Logger::logLevel() <=                                     \
        ysnet::base::Logger::LogLevel::ERROR) {                                \
      ysnet::base::Logger(ysnet::base::Logger::SourceFile(__FILE__), __LINE__, \
                          ysnet::base::Logger::LogLevel::ERROR)                \
          .format(fmt, ##__VA_ARGS__);                                         \
    }                                                                          \
  } while (0)

#define LOG_FATAL(fmt, ...)                                                    \
  do {                                                                         \
    ysnet::base::Logger(ysnet::base::Logger::SourceFile(__FILE__), __LINE__,   \
                        ysnet::base::Logger::LogLevel::FATAL)                  \
        .format(fmt, ##__VA_ARGS__);                                           \
  } while (0)
