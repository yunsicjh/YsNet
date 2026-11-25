#include "base/LogFile.h"

#include <cassert>
#include <cstdio>
#include <unistd.h>

namespace fs = std::filesystem;

namespace ysnet::base {
/**
 * @brief 单个文件的64KB标准全缓冲写入器
 *
 */
class LogFile::AppendFile : private noncopyable {
public:
  explicit AppendFile(const fs::path &filePath)
      : fp_(nullptr), writtenBytes_(0) {

    // C++17文件系统特性：if 父目录不存在，自动递归创建父目录
    if (filePath.has_parent_path()) {
      fs::create_directories(filePath.parent_path());
    } // namespace ysnet::base
    fp_ = std::fopen(filePath.string().c_str(), "a");
    if (fp_) {
      std::setvbuf(fp_, buffer_, _IOFBF, sizeof(buffer_));
    }
  }

  ~AppendFile() {
    if (fp_) {
      std::fclose(fp_);
    }
  }

  void append(const char *logline, size_t len) {
    if (!fp_) {
      return;
    }

    size_t written = 0;
    while (written < len) {
      size_t remain = len - written;
      size_t n = std::fwrite(logline + written, 1, remain, fp_);
      if (n != remain) {
        int err = std::ferror(fp_);
        if (err) {
          std::fprintf(stderr, "AppendFile::append() failed, error=%d\n", err);
          break;
        }
      }
      written += n;
    }
    writtenBytes_ += written;
  }

  void flush() {
    if (fp_) {
      std::fflush(fp_);
    }
  }

  [[nodiscard]] size_t writtenBytes() const { return writtenBytes_; }

private:
  std::FILE *fp_;          // 文件指针
  char buffer_[64 * 1024]; // 64KB标准全缓冲区
  size_t writtenBytes_;    // 已写入的字节数
};

/**
 * @brief LogFile
 *
 */

LogFile::LogFile(const std::filesystem::path &dir, const std::string &basename,
                 std::size_t rollSize, int flushInterval, int checkEveryN)
    : dir_(dir), basename_(basename), rollSize_(rollSize),
      flushInterval_(flushInterval), checkEveryN_(checkEveryN),
      lastRoll_(Timestamp::now()), lastFlush_(Timestamp::now()) {
  static_cast<void>(rollFile());
}

LogFile::~LogFile() = default;

[[nodiscard]] std::string LogFile::getLogFileName(const std::string &basename,
                                                  Timestamp now) {
  std::string filename;
  filename.reserve(basename.size() + 64);
  filename = basename;

  // 1. 直接复用 Timestamp 的自定义格式化能力！输出形如 .20261124-110000
  filename += now.toFormattedString(".%Y%m%d-%H%M%S");

  // 2.追加主机名
  char hostname[256] = {0};
  if (::gethostname(hostname, sizeof(hostname)) == 0) {
    filename += ".";
    filename += hostname;
  } else {
    filename += ".unknownhost";
  }

  // 3.追加进程ID
  char pidbuf[32] = {0};
  std::snprintf(pidbuf, sizeof(pidbuf), ".%d.log", ::getpid());
  filename += pidbuf;
  return filename;
}

[[nodiscard]] bool LogFile::rollFile() {
  Timestamp now = Timestamp::now();
  std::string filename = getLogFileName(basename_, now);
  fs::path filepath = dir_ / filename;

  if (fs::exists(filepath)) {
    const std::string suffix = ".log";
    const size_t suffixPos = filename.rfind(suffix);
    int sequence = 1;
    do {
      std::string sequenceFilename = filename;
      if (suffixPos != std::string::npos) {
        sequenceFilename.insert(suffixPos, "." + std::to_string(sequence));
      }
      filepath = dir_ / sequenceFilename;
      ++sequence;
    } while (fs::exists(filepath));
  }

  lastRoll_ = now;
  lastFlush_ = now;

  std::time_t seconds = Timestamp::Clock::to_time_t(now.timePoint());
  std::tm tm_now{};
  localtime_r(&seconds, &tm_now);
  lastDay_ = tm_now.tm_mday;

  file_ = std::make_unique<AppendFile>(filepath);
  return true;
}

void LogFile::flush() { file_->flush(); }

void LogFile::append(const char *logline, size_t len) {
  file_->append(logline, len);

  // 1. 检查是否达到单文件容量上限
  if (file_->writtenBytes() > rollSize_) {
    static_cast<void>(rollFile());
  } else {
    ++count_;
    if (count_ >= checkEveryN_) {
      count_ = 0;
      Timestamp now = Timestamp::now();
      // 通过 Timestamp 提取本地日期（纯标准 chrono 转换）
      std::time_t seconds = Timestamp::Clock::to_time_t(now.timePoint());
      std::tm tm_now{};
      localtime_r(&seconds, &tm_now);
      // 2. 检查是否跨天（日期变更）
      if (tm_now.tm_mday != lastDay_) {
        static_cast<void>(rollFile());
      }
      // 3. 检查是否超过刷新周期（利用我们自定义的 timeDifference）
      else if (timeDifference(now, lastFlush_) > flushInterval_) {
        lastFlush_ = now;
        file_->flush();
      }
    }
  }
}
} // namespace ysnet::base