#pragma once

#include "base/Timestamp.h"
#include "noncopyable.h"

#include <cstdint>
#include <functional>
#include <memory>
namespace ysnet::net {
class EventLoop;

class Channel : private noncopyable {
public:
  using EventCallback = std::function<void()>;
  using ReadEventCallback = std::function<void(base::Timestamp)>;

  Channel(EventLoop *loop, int fd);
  ~Channel();

  /**
   * @brief
   * 事件分发总入口，当fd上有事件就绪，由EventLoop调用该方法，
   * 分发给不同的回调函数处理
   * @param receiveTime
   */
  void handleEvent(base::Timestamp receiveTime);

  /**
   * @brief 设置回调函数
   *
   */
  void setReadCallback(ReadEventCallback cb) { readCallback_ = std::move(cb); }
  void setWriteCallback(EventCallback cb) { writeCallback_ = std::move(cb); }
  void setCloseCallback(EventCallback cb) { closeCallback_ = std::move(cb); }
  void setErrorCallback(EventCallback cb) { errorCallback_ = std::move(cb); }

  /**
   * @brief 绑定宿主对象的弱引用，防止在回调函数中宿主对象被销毁
   *
   */
  void tie(const std::shared_ptr<void> &obj);

  /**
   * @brief 基础状态访问
   *
   */
  [[nodiscard]] int fd() const noexcept { return fd_; }
  [[nodiscard]] uint32_t events() const noexcept { return events_; }
  [[nodiscard]] EventLoop *ownerLoop() const noexcept { return loop_; }

  void set_revents(uint32_t revt) noexcept { revents_ = revt; }

  /**
   * @brief 设置当前fd感兴趣的事件，并通知EventLoop更新内核监听事件
   *
   */
  void enableReading() {
    events_ |= KReadEvent;
    update();
  }
  void disableReading() {
    events_ &= ~KReadEvent;
    update();
  }
  void enableWriting() {
    events_ |= KWriteEvent;
    update();
  }
  void disableWriting() {
    events_ &= ~KWriteEvent;
    update();
  }
  void disableAll() {
    events_ = KNoneEvent;
    update();
  }

  /**
   * @brief 事件状态查询
   *
   */
  [[nodiscard]] bool isNoneEvent() const noexcept {
    return events_ == KNoneEvent;
  }
  [[nodiscard]] bool isReading() const noexcept {
    return (events_ & KReadEvent) != 0;
  }
  [[nodiscard]] bool isWriting() const noexcept {
    return (events_ & KWriteEvent) != 0;
  }

  // 供 EPollPoller 记录本 Channel 在 epoll 中的注册状态 (kNew=-1 / kAdded=1 /
  // kDeleted=2)
  [[nodiscard]] int index() const noexcept { return index_; }
  void set_index(int idx) noexcept { index_ = idx; }

  /**
   * @brief 从EventLoop中移除该Channel
   *
   */
  void remove();

private:
  void update(); // 通知EventLoop调用Poller::updateChannel()方法更新内核监听事件

  void handleEventWithGuard(base::Timestamp receiveTime);

  // 三类标准事件常量定义
  static const uint32_t KNoneEvent;
  static const uint32_t KReadEvent;
  static const uint32_t KWriteEvent;

  EventLoop *loop_;     // 所属的EventLoop
  const int fd_;        // 监听的文件描述符（不拥有所有权）
  uint32_t events_{0};  // 注册感兴趣的事件
  uint32_t revents_{0}; // epoll_wait返回的实际发生的事件
  int index_{-1};       // 在Poller中的状态，默认-1表示未添加到poller中

  std::weak_ptr<void>
      tie_; // 指向宿主对象的弱指针，防止在回调函数中宿主对象被销毁

  bool tied_{false};          // 是否绑定了宿主对象
  bool eventHandling_{false}; // 是否正在处理事件
  bool addedToLoop_{false};   // 是否已经添加到EventLoop中

  ReadEventCallback readCallback_;
  EventCallback writeCallback_;
  EventCallback closeCallback_;
  EventCallback errorCallback_;
};
} // namespace ysnet::net