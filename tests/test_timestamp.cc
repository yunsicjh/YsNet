#include "base/Timestamp.h"
#include <gtest/gtest.h>
#include <thread>

using ysnet::base::addTime;
using ysnet::base::Timestamp;

// 1. 测试默认构造与无效状态
TEST(TimestampTest, DefaultConstructor) {
  Timestamp t;
  EXPECT_FALSE(t.valid());
  EXPECT_EQ(t.microSecondsSinceEpoch(), 0);
}

// 2. 测试从指定的微秒数显式构造
TEST(TimestampTest, ExplicitConstruction) {
  int64_t microSeconds = 1234567890;
  Timestamp t(microSeconds);
  EXPECT_TRUE(t.valid());
  EXPECT_EQ(t.microSecondsSinceEpoch(), microSeconds);
}

// 3. 测试当前时间 now() 与时间单调递增性
TEST(TimestampTest, NowAndMonotonicity) {
  Timestamp t1 = Timestamp::now();
  EXPECT_TRUE(t1.valid());

  // 让线程短暂休眠 1 毫秒 (1000 微秒)
  std::this_thread::sleep_for(std::chrono::milliseconds(1));

  Timestamp t2 = Timestamp::now();
  EXPECT_TRUE(t2.valid());

  // 验证时间单调往后走
  EXPECT_LT(t1, t2); // t1 < t2
  EXPECT_LE(t1, t2); // t1 <= t2
}

// 4. 【核心验证】：测试反序列化的一致性（验证此前修复的精度截断 Bug）
TEST(TimestampTest, RoundTripEquality) {
  Timestamp t1 = Timestamp::now();
  int64_t microSeconds = t1.microSecondsSinceEpoch();

  // 从提取出的微秒重新还原对象
  Timestamp t2(microSeconds);

  // 断言必须精确相等！
  EXPECT_EQ(t1, t2);
  EXPECT_FALSE(t1 < t2);
  EXPECT_FALSE(t2 < t1);
}

// 5. 测试 addTime 算术运算
TEST(TimestampTest, AddTime) {
  Timestamp now = Timestamp::now();
  double deltaSeconds = 1.5; // 增加 1.5 秒 = 1500000 微秒

  Timestamp future = addTime(now, deltaSeconds);

  int64_t diff = future.microSecondsSinceEpoch() - now.microSecondsSinceEpoch();
  EXPECT_EQ(diff, 1500000);
}

// 6. 测试 toString() 字符串格式化
TEST(TimestampTest, ToStringFormat) {
  Timestamp now = Timestamp::now();
  std::string str = now.toString();

  // 验证格式 "YYYY-MM-DD HH:MM:SS.UUUUUU"，长度必须是固定的 26 个字符
  // 例如 "2026-11-18 22:30:00.123456"
  EXPECT_EQ(str.size(), 26);

  // 验证分隔符位置
  EXPECT_EQ(str[4], '-');
  EXPECT_EQ(str[7], '-');
  EXPECT_EQ(str[10], ' ');
  EXPECT_EQ(str[13], ':');
  EXPECT_EQ(str[16], ':');
  EXPECT_EQ(str[19], '.');
}