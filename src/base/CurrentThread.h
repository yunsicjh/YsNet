#pragma once
#include <cstdint>
namespace ysnet::base::CurrentThread {
// 声明线程局部变量（TLS）：每个线程各有一份独立拷贝
extern __thread int t_cachedTid;
extern __thread char t_tidString[32];
extern __thread int t_tidStringLength;
extern __thread const char *t_threadName;
// 第一次调用触发系统调用的内部函数
void cacheTid();
// 内联获取当前线程 TID（极速读取，零系统调用）
inline int tid() {
  if (__builtin_expect(t_cachedTid == 0, 0)) {
    cacheTid();
  }
  return t_cachedTid;
}
// 获取已经格式化好的 TID 字符串首地址
inline const char *tidString() { return t_tidString; }
// 获取 TID 字符串的实际长度
inline int tidStringLength() { return t_tidStringLength; }
// 获取当前线程名字
inline const char *name() { return t_threadName; }
// 判断当前线程是否是主线程 (Linux 下主线程的 tid == 进程 pid)
bool isMainThread();
} // namespace ysnet::base::CurrentThread