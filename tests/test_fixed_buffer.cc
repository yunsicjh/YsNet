#include "base/FixedBuffer.h"
#include <gtest/gtest.h>
#include <string>

using ysnet::base::FixedBuffer;
using ysnet::base::kSmallBuffer;

// 1. 测试初始化与基础追加
TEST(FixedBufferTest, BasicAppend) {
  FixedBuffer<kSmallBuffer> buf;
  EXPECT_EQ(buf.length(), 0);
  EXPECT_EQ(buf.avail(), kSmallBuffer);

  std::string msg = "Hello YsNet";
  buf.append(msg.data(), msg.size());

  EXPECT_EQ(buf.length(), msg.size());
  EXPECT_EQ(buf.avail(), kSmallBuffer - msg.size());
  EXPECT_EQ(buf.toStringView(), msg);
}

// 2. 测试边界保护（空间不足时拒绝写入，杜绝越界写）
TEST(FixedBufferTest, OverflowProtection) {
  FixedBuffer<10> buf; // 仅 10 字节容量的小 buffer
  EXPECT_EQ(buf.avail(), 10);

  // 尝试写入 12 字节的数据
  const char *str = "123456789012";
  buf.append(str, 12);

  // 空间不足，写入被拒绝，长度依旧为 0
  EXPECT_EQ(buf.length(), 0);
  EXPECT_EQ(buf.avail(), 10);
}

// 3. 测试 reset 复用
TEST(FixedBufferTest, Reset) {
  FixedBuffer<64> buf;
  buf.append("Test", 4);
  EXPECT_EQ(buf.length(), 4);

  buf.reset(); // 复用
  EXPECT_EQ(buf.length(), 0);
  EXPECT_EQ(buf.avail(), 64);
}

// 4. 测试 current() 与 add() 配合直接格式化
TEST(FixedBufferTest, DirectWriteWithAdd) {
  FixedBuffer<128> buf;

  // 直接向 buffer current 处调用 snprintf
  int written = std::snprintf(buf.current(), buf.avail(), "TID: %d, Code: %s",
                              1234, "OK");
  EXPECT_GT(written, 0);

  // 显式更新游标
  buf.add(static_cast<size_t>(written));

  EXPECT_EQ(buf.length(), written);
  EXPECT_EQ(buf.toString(), "TID: 1234, Code: OK");
}