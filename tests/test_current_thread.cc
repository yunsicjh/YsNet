#include "base/CurrentThread.h"
#include <gtest/gtest.h>
#include <mutex>
#include <set>
#include <thread>
#include <vector>

namespace CurrentThread = ysnet::base::CurrentThread;

// 1. 测试主线程的 TID 与 isMainThread
TEST(CurrentThreadTest, MainThread) {
  int tid = CurrentThread::tid();
  EXPECT_GT(tid, 0);

  // 主线程执行 isMainThread 必须返回 true
  EXPECT_TRUE(CurrentThread::isMainThread());

  // 多次调用获取到的 tid 必须一致且极速
  EXPECT_EQ(tid, CurrentThread::tid());

  // 字符串格式长度必须大于 0
  EXPECT_GT(CurrentThread::tidStringLength(), 0);
}

// 2. 测试多线程下每个子线程拥有全局唯一的 TID，且不是主线程
TEST(CurrentThreadTest, MultiThreadUniqueTid) {
  constexpr int kThreadNum = 4;
  std::vector<std::thread> threads;
  std::set<int> tids;
  std::mutex mtx;

  for (int i = 0; i < kThreadNum; ++i) {
    threads.emplace_back([&mtx, &tids]() {
      int myTid = CurrentThread::tid();
      EXPECT_GT(myTid, 0);

      // 子线程绝对不可能是主线程
      EXPECT_FALSE(CurrentThread::isMainThread());

      // 加锁记录每个线程的 tid
      std::lock_guard<std::mutex> lock(mtx);
      tids.insert(myTid);
    });
  }

  for (auto &th : threads) {
    th.join();
  }

  // 验证 4 个子线程各自拿到了 4 个完全互不相同的 TID
  EXPECT_EQ(tids.size(), kThreadNum);
}