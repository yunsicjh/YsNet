#include "net/Poller.h"
#include "net/Channel.h"
#include "net/EventLoop.h"
namespace ysnet::net {
Poller::Poller(EventLoop *loop) : ownerLoop_(loop) {}

bool Poller::hasChannel(Channel *channel) const {
  auto it = channels_.find(channel->fd());

  return it != channels_.end() && it->second == channel;
}

void Poller::assertInLoopThread() const { ownerLoop_->assertInLoopThread(); }
} // namespace ysnet::net