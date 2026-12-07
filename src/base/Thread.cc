#include "base/Thread.h"
#include "base/CurrentThread.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <future>
#include <pthread.h>

namespace ysnet::base {
std::atomic<int32_t> Thread::numCreated_{0};

Thread::Thread(ThreadFunc func, const std::string &name)
    : started_(false), joined_(false), thread_(nullptr), func_(std::move(func)),
      name_(name), tid_(0) {
  setDefaultName();
}

Thread::~Thread() {
  if (started_ && !joined_) {
    thread_->detach();
  }
}

void Thread::setDefaultName() {
  int num = numCreated_.fetch_add(1);
  if (name_.empty()) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "Thread%d", num);
    name_ = buf;
  }
}

void Thread::start() {
  std::promise<void> startPromise;
  auto startFuture = startPromise.get_future();
  thread_ = std::make_unique<std::thread>([this, &startPromise]() {
    // 1. 获取并缓存自己的内核 TID
    tid_ = CurrentThread::tid();
    // 2. 释放启动屏障，立即唤醒等待的主线程
    startPromise.set_value();
    // 3. 设置线程可观测性名字
    CurrentThread::t_threadName = name_.empty() ? "ysnetThread" : name_.c_str();

    // 截取前 15 字节以符合 Linux 内核限制
    char commName[16] = {0};
    std::strncpy(commName, CurrentThread::t_threadName, sizeof(commName) - 1);
    ::pthread_setname_np(::pthread_self(), commName);
    // 4. 执行真正的业务任务
    func_();
    CurrentThread::t_threadName = "finished";
  });

  startFuture.wait(); // 阻塞等待子线程启动完成
}

void Thread::join() {
  joined_ = true;
  if (thread_ && thread_->joinable()) {
    thread_->join();
  }
}
} // namespace ysnet::base