#include "base/AsyncLogging.h"
#include "base/Timestamp.h"

#include <chrono>
#include <cstdio>

namespace ysnet::base {

AsyncLogging::AsyncLogging(const std::filesystem::path &dir,
                           const std::string &basename, size_t rollSize,
                           int flushInterval)
    : flushInterval_(flushInterval), running_(false), dir_(dir),
      basename_(basename), rollSize_(rollSize),
      thread_([this]() { threadFunc(); }, "AsyncLogging"),
      currentBuffer_(std::make_unique<Buffer>()),
      nextBuffer_(std::make_unique<Buffer>()) {
  currentBuffer_->bzero();
  nextBuffer_->bzero();
  buffers_.reserve(16);
}

void AsyncLogging::start() {
  running_ = true;
  thread_.start(); // 启动后台线程（带启动屏障）
}

void AsyncLogging::stop() {
  running_ = false;
  cond_.notify_one();
  thread_.join(); // 等待后台线程刷完并安全退出
}

void AsyncLogging::append(const char *logline, size_t len) {
  std::lock_guard<std::mutex> lock(mutex_);

  // 1. 如果当前 4MB 缓冲区还能容纳，直接写入
  if (currentBuffer_->avail() > static_cast<int>(len)) {
    currentBuffer_->append(logline, len);
  } else {
    // 2. 当前缓冲区已满，推入队列
    buffers_.push_back(std::move(currentBuffer_));

    // 3. 启用备用缓冲区顶上
    if (nextBuffer_) {
      currentBuffer_ = std::move(nextBuffer_);
    } else {
      // 极罕见情况：前端日志瞬时吞吐极大，连备用缓冲区都用光了，被迫新开辟一块
      currentBuffer_ = std::make_unique<Buffer>();
    }
    currentBuffer_->append(logline, len);

    // 4. 唤醒后端线程开始刷盘
    cond_.notify_one();
  }
}

void AsyncLogging::threadFunc() {
  // 初始化底层落盘文件管理器
  LogFile output(dir_, basename_, rollSize_, false);

  // 后台专用的两块备用缓冲区
  BufferPtr newBuffer1 = std::make_unique<Buffer>();
  BufferPtr newBuffer2 = std::make_unique<Buffer>();
  newBuffer1->bzero();
  newBuffer2->bzero();

  BufferVector buffersToWrite;
  buffersToWrite.reserve(16);

  while (running_) {
    {
      std::unique_lock<std::mutex> lock(mutex_);
      // 如果缓冲区队列为空，等待 3 秒超时或者被前端唤醒
      if (buffers_.empty()) {
        cond_.wait_for(lock, std::chrono::seconds(flushInterval_));
      }

      // 将当前未写满的 currentBuffer_ 也推入队列，准备落盘
      buffers_.push_back(std::move(currentBuffer_));
      currentBuffer_ = std::move(newBuffer1); // 用 newBuffer1 补充给前端

      // 【核心高潮点】：O(1) 瞬间指针交换！
      buffersToWrite.swap(buffers_);

      if (!nextBuffer_) {
        nextBuffer_ = std::move(newBuffer2); // 用 newBuffer2 补充备用
      }
    } // 离开临界区，锁立即释放！前端网络线程完全自由！

    // 工业级防御：如果遇到日志雪崩堆积超过 25
    // 块（100MB），丢弃过载部分，防止服务 OOM
    if (buffersToWrite.size() > 25) {
      char buf[256];
      std::snprintf(
          buf, sizeof(buf), "Dropped log messages at %s, %zd larger buffers\n",
          Timestamp::now().toString().c_str(), buffersToWrite.size() - 2);
      std::fputs(buf, stderr);
      output.append(buf, std::strlen(buf));
      // 仅保留前 2 块，其余丢弃
      buffersToWrite.erase(buffersToWrite.begin() + 2, buffersToWrite.end());
    }

    // 安心在无锁状态下进行大块磁盘写入
    for (const auto &buffer : buffersToWrite) {
      output.append(buffer->data(), static_cast<size_t>(buffer->length()));
    }

    // 仅保留 2 块 buffer 供回收复用
    if (buffersToWrite.size() > 2) {
      buffersToWrite.resize(2);
    }

    // 回收复用，补充 newBuffer1
    if (!newBuffer1) {
      newBuffer1 = std::move(buffersToWrite.back());
      buffersToWrite.pop_back();
      newBuffer1->reset();
    }

    // 回收复用，补充 newBuffer2
    if (!newBuffer2) {
      newBuffer2 = std::move(buffersToWrite.back());
      buffersToWrite.pop_back();
      newBuffer2->reset();
    }

    buffersToWrite.clear();
    output.flush();
  }
  output.flush();
}

} // namespace ysnet::base