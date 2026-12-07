#pragma once

#include "base/CurrentThread.h"
#include "base/Timestamp.h"
#include "noncopyable.h"
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <unistd.h>
#include <vector>

namespace ysnet::net {
class Channel;
class Poller;
/**
 * @brief 事件循环类（Reactor 反应堆核心引擎）
 * 核心原则：One Loop Per Thread（每个线程至多拥有一个 EventLoop 对象）。
 * 负责驱动 Poller 等待 I/O 事件、分发活跃 Channel
 * 回调，并处理跨线程投递来的任务队列。
 */
class EventLoop : private noncopyable {
public:
  using Functor = std::function<void()>;
  EventLoop();
  ~EventLoop(); // 必须在 .cc 中实现，否则 unique_ptr<Poller/Channel>
                // 析构不完整类型会报错

  // 开启事件循环（必须在创建该 EventLoop 的线程中调用）
  void loop();

  // 退出事件循环（可安全跨线程调用）
  void quit();

  // 获取最近一次 epoll_wait 返回的微秒时间戳
  [[nodiscard]] base::Timestamp pollReturnTime() const noexcept {
    return pollReturnTime_;
  }

  // 在当前 Loop 所属线程中立刻执行 cb；若当前不在该线程，则转发至该线程排队执行
  void runInLoop(Functor cb);

  // 将 cb 放入待办任务队列，并唤醒 Loop 所属线程去执行它
  void queueInLoop(Functor cb);

  // 通过向 eventfd 写入 8 字节数据，唤醒沉睡中的 epoll_wait
  void wakeup();

  // 代理 Poller 对 Channel 进行增/删/改/查操作
  void updateChannel(Channel *channel);
  void removeChannel(Channel *channel);
  [[nodiscard]] bool hasChannel(Channel *channel) const;

  // 线程归属检查
  void assertInLoopThread() const {
    if (!isInLoopThread()) {
      abortNotInLoopThread();
    }
  }
  [[nodiscard]] bool isInLoopThread() const noexcept {
    return threadId_ == base::CurrentThread::tid();
  }
  // 获取当前线程所拥有的 EventLoop 指针（若当前线程未创建则返回 nullptr）
  [[nodiscard]] static EventLoop *getEventLoopOfCurrentThread() noexcept;

private:
  void abortNotInLoopThread() const;
  void handleRead();        // 响应 wakeupFd_ 可读事件，读走 8 字节清零计数器
  void doPendingFunctors(); // 交换并执行跨线程投递来的待办任务

  using ChannelList = std::vector<Channel *>;

  std::atomic<bool> looping_{false};                // 是否正在事件循环中
  std::atomic<bool> quit_{false};                   // 是否已请求退出循环
  std::atomic<bool> callingPendingFunctors_{false}; // 是否正在执行待办回调队列

  const pid_t threadId_;           // 创建并唯一拥有该 EventLoop 的线程 TID
  base::Timestamp pollReturnTime_; // Poller::poll 返回时间点
  std::unique_ptr<Poller> poller_; // 底层多路复用器
  int wakeupFd_;                   // 用于跨线程异步唤醒
  std::unique_ptr<Channel> wakeupChannel_; // 包装wakeupFd_的通道，EventLoop拥有
  ChannelList activeChannels_;             // 每轮poll返回的所有就绪活跃通道
  Channel *currentActiveChannel_{nullptr}; // 当前正在处理的通道指针
  std::mutex mutex_;                       // 保护pendingFunctors_的唯一细粒度锁
  std::vector<Functor> pendingFunctors_;   // 跨线程投递过来的待执行任务队列
};
} // namespace ysnet::net