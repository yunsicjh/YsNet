#include "base/Timestamp.h"

#include <cstdio>
#include <ctime>
namespace ysnet::base {
[[nodiscard]] std::string Timestamp::toString() const {
  char buf[64] = {0};

  std::time_t seconds = Clock::to_time_t(timePoint_);
  std::tm tm_time{};
  localtime_r(&seconds, &tm_time);

  int64_t microseconds = microSecondsSinceEpoch();

  auto microsecondsPart =
      static_cast<int>(microseconds % kMicroSecondsPerSecond);

  std::snprintf(buf, sizeof(buf), "%4d-%02d-%02d %02d:%02d:%02d.%06d",
                tm_time.tm_year + 1900, tm_time.tm_mon + 1, tm_time.tm_mday,
                tm_time.tm_hour, tm_time.tm_min, tm_time.tm_sec,
                microsecondsPart);

  return std::string(buf);
}

std::string Timestamp::toFormattedString(const char *fmt) const {
  char buf[64] = {0};
  std::time_t seconds = Clock::to_time_t(timePoint_);
  std::tm tm_time{};
  localtime_r(&seconds, &tm_time);

  std::strftime(buf, sizeof(buf), fmt, &tm_time);
  return std::string(buf);
}
} // namespace ysnet::base