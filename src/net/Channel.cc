#include "net/Channel.h"
#include "base/Logger.h"
#include "net/EventLoop.h"
#include <cassert>
#include <sys/epoll.h>

namespace ysnet::net {
const uint32_t Channel::KNoneEvent = 0;
const uint32_t Channel::KReadEvent = EPOLLIN | EPOLLPRI;
const uint32_t Channel::KWriteEvent = EPOLLOUT;

Channel::Channel(EventLoop *loop, int fd) : loop_(loop), fd_(fd) {}

Channel::~Channel() {
  // 工业级防御性断言：确保析构时既没有正在执行回调，也已经从 EventLoop/Poller
  // 中摘除
  assert(!eventHandling_);
  assert(!addedToLoop_);
}

void Channel::tie(const std::shared_ptr<void> &obj) {
  tie_ = obj;
  tied_ = true;
}

void Channel::update() {
  addedToLoop_ = true;
  loop_->updateChannel(this);
}

void Channel::remove() {
  assert(isNoneEvent());
  addedToLoop_ = false;
  loop_->removeChannel(this);
}

void Channel::handleEvent(base::Timestamp receiveTime) {
  if (tied_) {
    // 尝试将弱引用提升为强引用，保证回调期间宿主对象绝不析构
    std::shared_ptr<void> guard = tie_.lock();
    if (guard) {
      handleEventWithGuard(receiveTime);
    }
  } else {
    // 例如 Acceptor 或 EventLoop 内部的
    // wakeupChannel_（生命周期由成员直接绑定，无需 tie）
    handleEventWithGuard(receiveTime);
  }
}

void Channel::handleEventWithGuard(base::Timestamp receiveTime) {
  eventHandling_ = true;
  LOG_DEBUG("Channel::handleEvent fd=%d,revents=0x%x", fd_, revents_);

  // 1. 挂断且已无数据可读：触发关闭回调
  if ((revents_ & EPOLLHUP) && (revents_ & EPOLLIN)) {
    LOG_WARN("Channel::handleEvent() EPOLLHUP, fd=%d", fd_);
    if (closeCallback_) {
      closeCallback_();
    }
  }
  // 2. 发生套接字错误：触发错误回调
  if (revents_ & EPOLLERR) {
    if (errorCallback_) {
      errorCallback_();
    }
  }

  // 3. 可读事件 / 紧急带外数据 / 对端半关闭
  if (revents_ & (EPOLLIN | EPOLLPRI | EPOLLRDHUP)) {
    if (readCallback_) {
      readCallback_(receiveTime);
    }
  }

  // 4. 内核发送缓冲区可写：触发写回调

  if (revents_ & EPOLLOUT) {
    if (writeCallback_) {
      writeCallback_();
    }
  }
  eventHandling_ = false;
}
} // namespace ysnet::net
