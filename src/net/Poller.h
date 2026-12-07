#pragma once

#include "base/Timestamp.h"
#include "noncopyable.h"

#include <memory>
#include <unordered_map>
#include <vector>

namespace ysnet::net {
class Channel;
class EventLoop;

/**
 * @brief 多路事件分发器抽象基类（Poller）
 * 为 EventLoop 提供统一的 I/O 多路复用接口，屏蔽底层具体实现（如
 * epoll/poll/kqueue）。 注意：Poller 不拥有 Channel 对象，只负责监听与分发。
 */

class Poller : private noncopyable {
public:
  using ChannelList = std::vector<Channel *>;

  explicit Poller(EventLoop *loop);
  virtual ~Poller() = default;

  // 多路复用的核心接口
  virtual base::Timestamp poll(int timeoutMs, ChannelList *activeChannels) = 0;
  virtual void updateChannel(Channel *channel) = 0;
  virtual void removeChannel(Channel *channel) = 0;

  // 判断某个Channel是否在当前Poller中注册管理
  [[nodiscard]] virtual bool hasChannel(Channel *channel) const;

  // 静态工厂方法：获取当前平台默认的Poller实例
  [[nodiscard]] static std::unique_ptr<Poller>
  newDefaultPoller(EventLoop *loop);
  // 断言当前调用必须在所属EventLoopde 线程中执行
  void assertInLoopThread() const;

protected:
  // fd->Channel*的快速映射表
  using ChannelMap = std::unordered_map<int, Channel *>;
  ChannelMap channels_;

private:
  EventLoop *ownerLoop_; // 所属的EventLoop
};
} // namespace ysnet::net