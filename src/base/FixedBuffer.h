#pragma once

#include "noncopyable.h"
#include <cstddef>
#include <cstring>
#include <string>
#include <string_view>

namespace ysnet::base {

// 常用缓冲区容量大小定义
constexpr int kSmallBuffer = 4000;        // 4KB，用于单条日志的栈上格式化
constexpr int kLargeBuffer = 4000 * 1000; // 4MB，用于后端异步日志批量落盘

template <int SIZE> class FixedBuffer : private noncopyable {
public:
  FixedBuffer() : cur_(data_) {}
  ~FixedBuffer() = default;

  // 向缓冲区追加二进制/字符串数据
  void append(const char *buf, size_t len) noexcept {
    if (avail() > static_cast<int>(len)) {
      std::memcpy(cur_, buf, len);
      cur_ += len;
    }
  }

  // 获取缓冲区首地址
  [[nodiscard]] const char *data() const noexcept { return data_; }
  [[nodiscard]] char *data() noexcept { return data_; }

  // 获取当前已写入的数据长度
  [[nodiscard]] int length() const noexcept {
    return static_cast<int>(cur_ - data_);
  }

  // 获取当前可写位置的裸指针（供 snprintf 等外部直接填充）
  [[nodiscard]] char *current() noexcept { return cur_; }

  // 获取剩余可用空间字节数
  [[nodiscard]] int avail() const noexcept {
    return static_cast<int>(end() - cur_);
  }

  // 显式向前移动当前可写指针（通常在外部调用 snprintf 后配合使用）
  void add(size_t len) noexcept { cur_ += len; }

  // 重置游标（复用缓冲区，O(1) 清空）
  void reset() noexcept { cur_ = data_; }

  // 将全部内存清零（调试或安全清理时使用）
  void bzero() noexcept { std::memset(data_, 0, sizeof(data_)); }

  // C++17 零拷贝视图
  [[nodiscard]] std::string_view toStringView() const noexcept {
    return std::string_view(data_, static_cast<size_t>(length()));
  }

  // 转换为 std::string（测试或对外暴露时使用）
  [[nodiscard]] std::string toString() const {
    return std::string(data_, static_cast<size_t>(length()));
  }

private:
  [[nodiscard]] const char *end() const noexcept {
    return data_ + sizeof(data_);
  }

  char data_[SIZE];
  char *cur_;
};

} // namespace ysnet::base