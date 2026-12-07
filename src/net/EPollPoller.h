#pragma once
#include "net/Poller.h"

#include <sys/epoll.h>
#include <vector>

namespace ysnet::net {
/**
 * @brief 基于 Linux epoll（水平触发 LT 模式）的具体多路复用器实现
 */
class EPollPoller : public Poller {
public:
  explicit EPollPoller(EventLoop *loop);
  ~EPollPoller() override;
  base::Timestamp poll(int timeoutMs, ChannelList *activeChannels) override;
  void updateChannel(Channel *channel) override;
  void removeChannel(Channel *channel) override;

private:
  // 将 epoll_wait 返回的就绪事件填充进 activeChannels 列表
  void fillActiveChannels(int numEvents, ChannelList *activeChannels) const;

  // 实际调用 ::epoll_ctl(EPOLL_CTL_ADD / MOD / DEL) 更新内核红黑树
  void update(int operation, Channel *channel);

  static constexpr int KInitEventListSize = 16;
  using EventList = std::vector<struct epoll_event>;
  int epollfd_; // epoll实例句柄（EPollPoller拥有所有权，析构必须关闭）
  EventList events_;
};
} // namespace ysnet::net