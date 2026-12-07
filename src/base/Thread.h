#pragma once

#include "noncopyable.h"
#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <unistd.h>

namespace ysnet::base {
class Thread : private noncopyable {
public:
  using ThreadFunc = std::function<void()>;

  /**
   * @brief Construct a new Thread object
   *
   * @param func 线程执行函数
   * @param name 线程名称（可选，默认空字符串）
   */
  explicit Thread(ThreadFunc func, const std::string &name = std::string());

  /**
   * @brief Destroy the Thread object，若线程仍在运行且未被 join，安全
   * detach，防止崩溃
   *
   */
  ~Thread();

  /**
   * @brief 启动线程，阻塞直到子线程真实启动并获取到TID
   *
   */
  void start();

  /**
   * @brief 等待线程执行完毕
   *
   */
  void join();

  [[nodiscard]] bool started() const noexcept { return started_; }
  [[nodiscard]] bool joined() const noexcept { return joined_; }
  [[nodiscard]] pid_t tid() const noexcept { return tid_; }
  [[nodiscard]] const std::string &name() const noexcept { return name_; }

  [[nodiscard]] static int numCreated() noexcept { return numCreated_.load(); }

private:
  void setDefaultName();

  bool started_{false};
  bool joined_{false};
  std::unique_ptr<std::thread> thread_;
  ThreadFunc func_;
  std::string name_;
  pid_t tid_;

  static std::atomic<int32_t> numCreated_; // 线程总数统计
};
} // namespace ysnet::base