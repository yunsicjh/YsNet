#pragma once
#include "base/Timestamp.h"
#include "noncopyable.h"
#include <ctime>
#include <filesystem>
#include <memory>
#include <string>

namespace ysnet::base {
class LogFile : private noncopyable {
public:
  /**
   * @brief 构造函数，指定日志目录，基础文件名，单文件滚动大小阈值，刷新间隔
   *
   * @param dir 日志文件存放目录
   * @param basename 日志文件基础名称
   * @param rollSize 单个日志文件滚动大小阈值，单位：字节，默认20MB
   * @param flushInterval 日志刷新间隔，单位：秒，默认3秒
   *@param checkEveryN 每写入N次日志后检查一次是否需要滚动或刷新，默认1024次
   */
  LogFile(const std::filesystem::path &dir, const std::string &basename,
          std::size_t rollSize = 20 * 1024 * 1024, int flushInterval = 3,
          int checkEveryN = 1024);

  ~LogFile();

  // 写入日志行（非线程安全，由后台专用的 AsyncLogging 线程单独调用）
  void append(const char *logline, std::size_t len);
  // 强制冲刷到磁盘
  void flush();
  // 滚动文件（关闭当前文件，创建带新时间戳的新文件）
  [[nodiscard]] bool rollFile();

private:
  class AppendFile;

  [[nodiscard]] static std::string getLogFileName(const std::string &basename,
                                                  Timestamp now);
  const std::filesystem::path dir_; // 日志文件存放目录
  const std::string basename_;      // 日志文件基础名称
  const std::size_t rollSize_;      // 单个日志文件滚动大小
  const int flushInterval_;         // 日志刷新间隔
  const int checkEveryN_;           // 每写入N次日志后检查一次是否需要滚动或刷新

  int count_{0};           // 写入次数计数器
  int lastDay_{0};         // 上一次滚动的日期（用于判断是否需要按天滚动）
  Timestamp lastRoll_{0};  // 上一次滚动的时间
  Timestamp lastFlush_{0}; // 上一次刷新日志的时间

  std::unique_ptr<AppendFile> file_; // 当前正在使用的文件对象

  static constexpr int kRollPerSeconds =
      60 * 60 * 24; // 日志文件滚动周期1天，单位：秒
};
} // namespace ysnet::base