#pragma once

#include <chrono>
#include <cstdint>
#include <string>
namespace ysnet::base {
/**
 * @brief A class representing a timestamp with microsecond precision.
 *
 */
class Timestamp {
public:
  using Clock = std::chrono::system_clock;
  using Microseconds = std::chrono::microseconds;
  using TimePoint = std::chrono::time_point<Clock, Microseconds>;

  static constexpr int64_t kMicroSecondsPerSecond = 1000 * 1000;

  /**
   * @brief Construct a new Timestamp object
   *
   */
  Timestamp() : timePoint_(TimePoint{}) {}
  explicit Timestamp(TimePoint tp) : timePoint_(tp) {}
  explicit Timestamp(int64_t microSecondsSinceEpoch)
      : timePoint_(Microseconds(microSecondsSinceEpoch)) {}

  /**
   * @brief Get the current timestamp
   *
   * @return Timestamp
   */
  static Timestamp now() {
    return Timestamp(std::chrono::time_point_cast<Microseconds>(Clock::now()));
  }

  /**
   * @brief Get the timestamp as a string in the format "YYYY-MM-DD
   * HH:MM:SS.UUUUUU"
   *
   * @return std::string
   */
  [[nodiscard]] std::string toString() const;

  // 按照 strftime 格式进行自定义格式化输出（如 "%Y%m%d-%H%M%S"）
  [[nodiscard]] std::string
  toFormattedString(const char *fmt = "%Y-%m-%d %H:%M:%S") const;

  [[nodiscard]] int64_t microSecondsSinceEpoch() const {
    return timePoint_.time_since_epoch().count();
  }

  [[nodiscard]] TimePoint timePoint() const { return timePoint_; }

  [[nodiscard]] bool valid() const {
    return timePoint_.time_since_epoch().count() > 0;
  }

  bool operator<(const Timestamp &rhs) const {
    return timePoint_ < rhs.timePoint_;
  }
  bool operator==(const Timestamp &rhs) const {
    return timePoint_ == rhs.timePoint_;
  }
  bool operator<=(const Timestamp &rhs) const {
    return timePoint_ <= rhs.timePoint_;
  }

private:
  TimePoint timePoint_{};
};
inline Timestamp addTime(Timestamp timestamp, double seconds) {
  auto delta = std::chrono::duration_cast<Timestamp::Microseconds>(
      std::chrono::duration<double>(seconds));

  return Timestamp(timestamp.timePoint() + delta);
}

// 计算两个时间戳之间的差值（返回以秒为单位的浮点数，high - low）
inline double timeDifference(Timestamp high, Timestamp low) {
  int64_t diff = high.microSecondsSinceEpoch() - low.microSecondsSinceEpoch();
  return static_cast<double>(diff) / Timestamp::kMicroSecondsPerSecond;
}
} // namespace ysnet::base