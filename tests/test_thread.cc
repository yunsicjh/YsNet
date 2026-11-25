#include "base/CurrentThread.h"
#include "base/Thread.h"
#include <atomic>
#include <chrono>
#include <gtest/gtest.h>

using ysnet::base::Thread;

// 1. 验证延迟启动与默认命名
TEST(ThreadTest, DefaultNameAndDeferredStart) {
  int beforeCount = Thread::numCreated();

  // 构造对象，此时操作系统底层线程不应启动
  Thread t([]() {});

  EXPECT_EQ(Thread::numCreated(), beforeCount + 1);
  EXPECT_FALSE(t.started());
  EXPECT_FALSE(t.joined());
  EXPECT_EQ(t.tid(), 0);
  EXPECT_TRUE(t.name().rfind("Thread-", 0) == 0); // 前缀应为 Thread-
}

// 2. 【核心验证】：验证启动屏障与 TID 零时序竞争
TEST(ThreadTest, StartBarrierGuaranteesTid) {
  std::atomic<bool> executed{false};

  Thread t([&executed]() { executed = true; }, "WorkerThread");

  EXPECT_EQ(t.name(), "WorkerThread");
  t.start();

  // 重点断言：start() 只要返回，tid() 必须立刻是大于 0 的有效内核 ID！
  EXPECT_GT(t.tid(), 0);
  EXPECT_TRUE(t.started());

  t.join();
  EXPECT_TRUE(t.joined());
  EXPECT_TRUE(executed.load());
}

// 3. 验证 RAII 析构安全（未调用 join 时不触发 crash）
TEST(ThreadTest, DestructorAutoDetach) {
  std::atomic<bool> running{true};
  {
    Thread t([&running]() {
      while (running) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
      }
    });
    t.start();
    EXPECT_TRUE(t.started());
    // 离开此局部作用域，t 被析构！标准 std::thread 会直接 crash，封装后必须安全
    // detach
  }

  // 唤醒后台分离的线程，让其正常退出
  running = false;
  std::this_thread::sleep_for(std::chrono::milliseconds(20));
}