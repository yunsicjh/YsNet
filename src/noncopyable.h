#pragma once
namespace ysnet {
/**
 * @brief 防止对象被拷贝的基类
 *
 *
 */
class noncopyable {
public:
  noncopyable(const noncopyable &) = delete;
  noncopyable &operator=(const noncopyable &) = delete;

protected:
  noncopyable() = default;
  ~noncopyable() = default;

  noncopyable(noncopyable &&) = default;
  noncopyable &operator=(noncopyable &&) = default;
};
} // namespace ysnet