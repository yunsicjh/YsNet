#include "base/LogFile.h"
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <vector>

namespace fs = std::filesystem;
using ysnet::base::LogFile;

TEST(LogFileTest, BasicWriteAndAutoDirectory) {
  fs::path testDir = "./test_logs";

  // 清理之前的旧测试目录
  if (fs::exists(testDir)) {
    fs::remove_all(testDir);
  }

  {
    // 构造 LogFile，测试目录尚未创建，C++17 filesystem 会自动创建它
    LogFile logFile(testDir, "test_app", 1024 * 1024 /* 1MB */);

    std::string msg = "[2026-11-23 15:00:00][INFO] Test message 1\n";
    logFile.append(msg.data(), msg.size());
    logFile.flush();
  }

  // 验证目录已被成功创建
  EXPECT_TRUE(fs::exists(testDir));
  EXPECT_TRUE(fs::is_directory(testDir));

  // 遍历目录，验证确实生成了以 "test_app." 开头、".log" 结尾的文件
  int fileCount = 0;
  for (const auto &entry : fs::directory_iterator(testDir)) {
    if (entry.is_regular_file()) {
      std::string filename = entry.path().filename().string();
      EXPECT_TRUE(filename.rfind("test_app.", 0) == 0);
      EXPECT_TRUE(filename.size() >= 4 &&
                  filename.compare(filename.size() - 4, 4, ".log") == 0);
      EXPECT_GT(fs::file_size(entry.path()), 0);
      ++fileCount;
    }
  }
  EXPECT_EQ(fileCount, 1);

  // 清理临时测试文件
  fs::remove_all(testDir);
}

// 测试按文件大小自动滚动（Roll by size）
TEST(LogFileTest, RollBySize) {
  fs::path testDir = "./test_logs_roll";
  if (fs::exists(testDir)) {
    fs::remove_all(testDir);
  }

  {
    // 设置极小的 rollSize = 100 字节，强迫其频繁滚动
    LogFile logFile(testDir, "roll_app", 100);

    std::string line = "1234567890\n"; // 11 字节
    for (int i = 0; i < 30; ++i) {     // 总计写入 330 字节
      logFile.append(line.data(), line.size());
    }
    logFile.flush();
  }

  // 检查目录下的文件数量，应该滚动生成了多个日志切片
  int fileCount = 0;
  for (const auto &entry : fs::directory_iterator(testDir)) {
    if (entry.is_regular_file()) {
      ++fileCount;
    }
  }
  EXPECT_GT(fileCount, 1);

  fs::remove_all(testDir);
}