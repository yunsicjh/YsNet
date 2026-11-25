#pragma once
#include "base/FixedBuffer.h"
#include "base/LogFile.h"
#include "base/Thread.h"
#include "base/noncopyable.h"
#include <atomic>
#include <condition_variable>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace ysnet::base {
class AsyncLogging : private noncopyable {

public:
  AsyncLogging(const std::filesystem::path &dir, const std::string &basename,
               size_t rollSize, int flushInterval = 3);

  ~AsyncLogging() {
    if (running_) {
      stop();
    }
  }
  // 前端多线程并发调用的追加接口
  void append(const char *logline, size_t len);
  // 启动后台刷盘线程
  void start();
  // 停止后台刷盘线程并冲刷剩余日志
  void stop();

private:
  using Buffer = FixedBuffer<kLargeBuffer>; // 4MB大缓冲区
  using BufferPtr = std::unique_ptr<Buffer>;
  using BufferVector = std::vector<BufferPtr>;

  void threadFunc();

  const int flushInterval_{3}; // 默认3秒超时落盘
  std::atomic<bool> running_{false};
  const std::filesystem::path dir_;
  const std::string basename_;
  const size_t rollSize_;

  Thread thread_; // 驱动后台刷盘的专属线程
  std::mutex mutex_;
  std::condition_variable cond_;

  // 前端双缓冲
  BufferPtr currentBuffer_; // 当前正在写入的缓冲区
  BufferPtr nextBuffer_;    // 备用缓冲区
  BufferVector buffers_;    // 等待后端写盘的已满缓冲队列
};
} // namespace ysnet::base