#include "base/Logger.h"
#include <gtest/gtest.h>
#include <string>
#include <thread>
#include <vector>

using ysnet::base::Logger;

// 1. 验证日志格式拼装与重定向
TEST(LoggerTest, CustomOutputAndFormat) {
  std::string capturedLog;

  // 将日志输出重定向到我们的 string 中
  Logger::setOutput([&capturedLog](const char *msg, size_t len) {
    capturedLog.append(msg, len);
  });

  LOG_INFO("Hello %s, number: %d", "YsNet", 2026);

  // 验证截获的内容包含格式关键要素
  EXPECT_TRUE(capturedLog.find("[INFO ]") != std::string::npos);
  EXPECT_TRUE(capturedLog.find("test_logger.cc:") != std::string::npos);
  EXPECT_TRUE(capturedLog.find("Hello YsNet, number: 2026\n") !=
              std::string::npos);

  // 恢复默认标准输出
  Logger::setOutput(
      [](const char *msg, size_t len) { std::fwrite(msg, 1, len, stdout); });
}

// 2. 【核心验证】：验证 do ... while (0) 彻底修复悬空 else
TEST(LoggerTest, DanglingElseProtection) {
  bool elseExecuted = false;

  // 模拟 condition 为 false，必须走 else
  if (false)
    LOG_INFO("This should not be logged");
  else
    elseExecuted = true;

  EXPECT_TRUE(elseExecuted);
}

// 3. 多线程并发打印日志
TEST(LoggerTest, MultiThreadLogging) {
  std::vector<std::thread> threads;
  for (int i = 0; i < 4; ++i) {
    threads.emplace_back([i]() {
      for (int j = 0; j < 5; ++j) {
        LOG_INFO("Thread worker %d printing sequence %d", i, j);
      }
    });
  }
  for (auto &th : threads) {
    th.join();
  }
}