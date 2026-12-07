#include "net/EPollPoller.h"
#include "net/Poller.h"
namespace ysnet::net {
std::unique_ptr<Poller> Poller::newDefaultPoller(EventLoop *loop) {
  return std::make_unique<EPollPoller>(loop);
}
} // namespace ysnet::net