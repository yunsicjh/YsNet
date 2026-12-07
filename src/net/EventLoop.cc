#include "net/EventLoop.h"
#include "base/Logger.h"
#include "net/Channel.h"
#include "net/Poller.h"
#include <cassert>
#include <cerrno>
#include <cstring>
#include <sys/eventfd.h>

namespace ysnet::net {
namespace {
// 线程局部存储指针：强约束 One Loop Per Thread
__thread EventLoop *t_loopInThisThread = nullptr;

// epoll_wait 默认超时时间：10 秒（10000 毫秒）
constexpr int kPollTimeMs = 10000;

// 创建非阻塞且带 FD_CLOEXEC 标志的 Linux eventfd
int createEventfd() {
  int evtfd = ::eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
  if (evtfd < 0) {
    LOG_FATAL("Failed to create eventfd, error=%d (%s)", errno,
              std::strerror(errno));
  }
  return evtfd;
}
} // namespace
EventLoop *EventLoop::getEventLoopOfCurrentThread() noexcept {
  return t_loopInThisThread;
}

EventLoop::EventLoop()
    : threadId_(base::CurrentThread::tid()),
      poller_(Poller::newDefaultPoller(this)), wakeupFd_(createEventfd()),
      wakeupChannel_(std::make_unique<Channel>(this, wakeupFd_)) {
  LOG_DEBUG("EventLoop created %p in thread %d", static_cast<void *>(this),
            threadId_);

  if (t_loopInThisThread != nullptr) {
    LOG_FATAL("Another EventLoop %p exists in this thread %d",
              static_cast<void *>(t_loopInThisThread), threadId_);
  } else {
    t_loopInThisThread = this;
  }
  // 注册 wakeupFd_ 的读事件回调，并向 epoll 开启读事件监听
  wakeupChannel_->setReadCallback([this](base::Timestamp) { handleRead(); });
  wakeupChannel_->enableReading();
}

EventLoop::~EventLoop() {
  LOG_DEBUG("EventLoop %p of thread %d destructs in thread %d",
            static_cast<void *>(this), threadId_, base::CurrentThread::tid());
  // 规范摘除 wakeupChannel_ 并关闭自己拥有的 wakeupFd_
  wakeupChannel_->disableAll();
  wakeupChannel_->remove();
  ::close(wakeupFd_);
  t_loopInThisThread = nullptr;
}

void EventLoop::loop() {
  assert(!looping_);
  assertInLoopThread();
  looping_ = true;
  quit_ = false;
  LOG_INFO("EventLoop %p start looping", static_cast<void *>(this));

  while (!quit_) {
    activeChannels_.clear();
    // 1. 阻塞等待内核事件就绪
    pollReturnTime_ = poller_->poll(kPollTimeMs, &activeChannels_);

    // 2. 分发并处理所有就绪 Channel 的回调
    for (Channel *channel : activeChannels_) {
      currentActiveChannel_ = channel;
      currentActiveChannel_->handleEvent(pollReturnTime_);
    }
    currentActiveChannel_ = nullptr;

    // 3. 执行跨线程投递进来的待办任务
    doPendingFunctors();
  }
  LOG_INFO("EventLoop %p stop looping", static_cast<void *>(this));
  looping_ = false;
}

void EventLoop::quit() {
  quit_ = true;
  // 如果是在其他线程调用 quit()，必须唤醒可能正睡眠在 epoll_wait 中的 Loop 线程
  if (!isInLoopThread()) {
    wakeup();
  }
}

void EventLoop::runInLoop(Functor cb) {
  if (isInLoopThread()) {
    // 就在本线程内：零开销直接同步执行
    cb();
  } else {
    // 跨线程调用：安全推入队列并唤醒目标线程执行
    queueInLoop(std::move(cb));
  }
}

void EventLoop::queueInLoop(Functor cb) {
  {
    std::lock_guard<std::mutex> lock(mutex_);
    pendingFunctors_.emplace_back(std::move(cb));
  }
  // 如果跨线程投递，或者当前 Loop
  // 正在执行待办队列（本轮新增任务需立即在下一轮处理），都需要唤醒
  if (!isInLoopThread() || callingPendingFunctors_) {
    wakeup();
  }
}

void EventLoop::wakeup() {
  uint64_t one = 1;
  ssize_t n = ::write(wakeupFd_, &one, sizeof(one));
  if (n != static_cast<ssize_t>(sizeof(one))) {
    LOG_ERROR("EventLoop::wakeup() writes %zd bytes instead of 8", n);
  }
}

void EventLoop::handleRead() {
  uint64_t one = 1;
  ssize_t n = ::read(wakeupFd_, &one, sizeof(one));
  if (n != static_cast<ssize_t>(sizeof(one))) {
    LOG_ERROR("EventLoop::handleRead() reads %zd bytes instead of 8", n);
  }
}

void EventLoop::doPendingFunctors() {
  std::vector<Functor> functors;
  callingPendingFunctors_ = true;

  {
    // O(1) 指针交换，把锁的持有时间缩减到极致，同时防止回调重入引发死锁
    std::lock_guard<std::mutex> lock(mutex_);
    functors.swap(pendingFunctors_);
  }
  for (const Functor &functor : functors) {
    functor();
  }
  callingPendingFunctors_ = false;
}

void EventLoop::updateChannel(Channel *channel) {
  assert(channel->ownerLoop() == this);
  assertInLoopThread();
  poller_->updateChannel(channel);
}

void EventLoop::removeChannel(Channel *channel) {
  assert(channel->ownerLoop() == this);
  assertInLoopThread();
  poller_->removeChannel(channel);
}

bool EventLoop::hasChannel(Channel *channel) const {
  assert(channel->ownerLoop() == this);
  assertInLoopThread();
  return poller_->hasChannel(channel);
}

void EventLoop::abortNotInLoopThread() const {
  LOG_FATAL("EventLoop::abortNotInLoopThread - EventLoop %p was created in "
            "threadId_=%d, current thread tid=%d",
            static_cast<void *>(const_cast<EventLoop *>(this)), threadId_,
            base::CurrentThread::tid());
}
} // namespace ysnet::net