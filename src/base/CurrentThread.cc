#include "base/CurrentThread.h"
#include <cstdio>
#include <sys/syscall.h>
#include <unistd.h>

namespace ysnet::base::CurrentThread {

// 定义真正的 TLS 变量实体
__thread int t_cachedTid = 0;
__thread char t_tidString[32] = {0};
__thread int t_tidStringLength = 0;
__thread const char *t_threadName = "default";

void cacheTid() {
  if (t_cachedTid == 0) {
    // 调用 Linux 原生 SYS_gettid 系统调用获取内核唯一线程 ID
    t_cachedTid = static_cast<pid_t>(::syscall(SYS_gettid));

    // 预先格式化为字符串，方便日志直接 memcpy，例如格式为 " 12345 "
    t_tidStringLength =
        std::snprintf(t_tidString, sizeof(t_tidString), "%5d ", t_cachedTid);
  }
}

bool isMainThread() {
  // 在 Linux 下，主线程的内核线程号 TID 等于进程号 PID
  return tid() == ::getpid();
}

} // namespace ysnet::base::CurrentThread