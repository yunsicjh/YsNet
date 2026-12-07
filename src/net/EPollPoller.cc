#include "net/EPollPoller.h"
#include "base/Logger.h"
#include "net/Channel.h"
#include <cassert>
#include <cerrno>
#include <cstring>
#include <unistd.h>

namespace ysnet::net {
namespace {
// Channel 在 EPollPoller 中的三种状态标记
constexpr int kNew = -1;    // 未添加到 channels_ map，也未添加到 epoll
constexpr int kAdded = 1;   // 已添加到 channels_ map，且正在 epoll 上监听
constexpr int kDeleted = 2; // 仍在 channels_ map，但已从 epoll 上暂时摘除}

const char *operationToString(int op) {
  switch (op) {
  case EPOLL_CTL_ADD:
    return "ADD";
  case EPOLL_CTL_DEL:
    return "DEL";
  case EPOLL_CTL_MOD:
    return "MOD";
  default:
    return "Unknown Operation";
  }
}
} // namespace

EPollPoller::EPollPoller(EventLoop *loop)
    : Poller(loop), epollfd_(::epoll_create1(EPOLL_CLOEXEC)),
      events_(KInitEventListSize) {
  if (epollfd_ < 0) {
    LOG_FATAL("EPollPoller::EPollPoller epoll_create1 error=%d (%s)", errno,
              std::strerror(errno));
  }
}

EPollPoller::~EPollPoller() { ::close(epollfd_); }

base::Timestamp EPollPoller::poll(int timeoutMs, ChannelList *activeChannels) {
  LOG_DEBUG("EPollPoller::poll() fd total count=%zu", channels_.size());

  int numEvents = ::epoll_wait(epollfd_, events_.data(),
                               static_cast<int>(events_.size()), timeoutMs);
  // 关键细节：第一时间保存 errno，避免后续调用 Timestamp::now() 或打日志冲掉它

  int savedErrno = errno;
  base::Timestamp now(base::Timestamp::now());

  if (numEvents > 0) {
    LOG_DEBUG("EPollPoller::poll() %d events happened", numEvents);
    fillActiveChannels(numEvents, activeChannels);

    if (const size_t size = events_.size();
        static_cast<size_t>(numEvents) == size) {
      events_.resize(size * 2);
    }
  } else if (numEvents == 0) {
    LOG_DEBUG("EPollPoller::poll() nothing happened");
  } else {
    // 如果不是被系统信号中断 (EINTR)，则属于真正的异常错误
    if (savedErrno != EINTR) {
      errno = savedErrno;
      LOG_ERROR("EPollPoller::poll() error=%d (%s)", savedErrno,
                std::strerror(savedErrno));
    }
  }
  return now;
}

void EPollPoller::fillActiveChannels(int numEvents,
                                     ChannelList *activeChannels) const {
  assert(static_cast<size_t>(numEvents) <= events_.size());
  for (size_t i = 0; i < static_cast<size_t>(numEvents); ++i) {
    auto *channel = static_cast<Channel *>(events_[i].data.ptr);
    channel->set_revents(events_[i].events);
    activeChannels->push_back(channel);
  }
}

void EPollPoller::updateChannel(Channel *channel) {
  assertInLoopThread();

  const int index = channel->index();
  const int fd = channel->fd();
  LOG_DEBUG("EPollPoller::updateChannel fd=%d events=0x%x index=%d", fd,
            channel->events(), index);

  if (index == kNew || index == kDeleted) {
    if (index == kNew) {
      assert(channels_.find(fd) == channels_.end());
      channels_[fd] = channel;
    } else { // index==KDeleted
      assert(channels_.find(fd) != channels_.end());
      assert(channels_[fd] == channel);
    }
    channel->set_index(kAdded);
    update(EPOLL_CTL_ADD, channel);
  } else { // index==KAdded
    if (channel->isNoneEvent()) {
      // 暂不关注任何事件，从内核摘除，但保留在map中
      update(EPOLL_CTL_DEL, channel);
      channel->set_index(kDeleted);
    } else {
      update(EPOLL_CTL_MOD, channel);
    }
  }
}

void EPollPoller::update(int operation, Channel *channel) {
  struct epoll_event event{};
  event.events = channel->events();
  event.data.ptr = channel;
  const int fd = channel->fd();

  if (::epoll_ctl(epollfd_, operation, fd, &event) < 0) {
    if (operation == EPOLL_CTL_DEL) {
      LOG_ERROR("epoll_ctl op=%s fd=%d error=%d (%s)",
                operationToString(operation), fd, errno, std::strerror(errno));
    } else {
      LOG_FATAL("epoll_ctl op=%s fd=%d error=%d (%s)",
                operationToString(operation), fd, errno, std::strerror(errno));
    }
  }
}

void EPollPoller::removeChannel(Channel *channel) {
  assertInLoopThread();
  const int fd = channel->fd();
  LOG_DEBUG("EPollPoller::removeChannel fd=%d", fd);

  assert(channels_.find(fd) != channels_.end());
  assert(channels_[fd] == channel);
  assert(channel->isNoneEvent());

  const int index = channel->index();
  assert(index == kAdded || index == kDeleted);

  [[maybe_unused]] size_t n = channels_.erase(fd);
  assert(n == 1);
  //   (void)n; // 防止 Release 模式关闭 assert 后产生 unused variable 警告

  if (index == kAdded) {
    update(EPOLL_CTL_DEL, channel);
  }
  channel->set_index(kNew);
}
} // namespace ysnet::net