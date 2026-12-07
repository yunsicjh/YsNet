#include "base/Thread.h"
#include "base/Timestamp.h"
#include "net/Channel.h"
#include "net/EventLoop.h"

#include <atomic>
#include <chrono>
#include <gtest/gtest.h>
#include <memory>
#include <sys/timerfd.h>
#include <unistd.h>

using ysnet::base::Thread;
using ysnet::base::Timestamp;
using ysnet::net::Channel;
using ysnet::net::EventLoop;

// 1. 验证 One Loop Per Thread 线程归属与 TLS 指针生命周期
TEST(ReactorTest, OneLoopPerThread) {
  EXPECT_EQ(EventLoop::getEventLoopOfCurrentThread(), nullptr);

  {
    EventLoop loop;
    EXPECT_EQ(EventLoop::getEventLoopOfCurrentThread(), &loop);
    EXPECT_TRUE(loop.isInLoopThread());

    // 在子线程中验证：子线程与主线程 Loop 互相隔离
    Thread subThread(
        [&loop]() {
          EXPECT_EQ(EventLoop::getEventLoopOfCurrentThread(), nullptr);
          EXPECT_FALSE(loop.isInLoopThread());

          EventLoop subLoop;
          EXPECT_EQ(EventLoop::getEventLoopOfCurrentThread(), &subLoop);
          EXPECT_TRUE(subLoop.isInLoopThread());
        },
        "SubLoopChecker");

    subThread.start();
    subThread.join();
  }

  // 主线程 Loop 析构后，TLS 指针必须自动清空
  EXPECT_EQ(EventLoop::getEventLoopOfCurrentThread(), nullptr);
}

// 2. 验证真实 Linux timerfd -> Channel -> EPollPoller -> EventLoop
// 全链路事件流转
TEST(ReactorTest, TimerfdChannelLoopIntegration) {
  EventLoop loop;

  // 创建 Linux 单调非阻塞定时器句柄
  int timerfd = ::timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC);
  ASSERT_GE(timerfd, 0);

  Channel timerChannel(&loop, timerfd);
  std::atomic<bool> timerTriggered{false};

  timerChannel.setReadCallback([&](Timestamp receiveTime) {
    EXPECT_TRUE(receiveTime.valid());

    // 水平触发 LT 模式下必须读走 8 字节超时计数
    uint64_t howmany = 0;
    ssize_t n = ::read(timerfd, &howmany, sizeof(howmany));
    EXPECT_EQ(n, static_cast<ssize_t>(sizeof(howmany)));

    timerTriggered = true;
    loop.quit();
  });
  timerChannel.enableReading();

  // 设定 50ms 后触发一次超时
  struct itimerspec howlong{};
  howlong.it_value.tv_sec = 0;
  howlong.it_value.tv_nsec = 50 * 1000 * 1000; // 50 毫秒
  ASSERT_EQ(::timerfd_settime(timerfd, 0, &howlong, nullptr), 0);

  Timestamp start = Timestamp::now();
  loop.loop();
  double elapsed = ysnet::base::timeDifference(Timestamp::now(), start);

  EXPECT_TRUE(timerTriggered.load());
  // 验证远小于 10 秒的 epoll_wait 默认超时（应在 50ms 左右返回）
  EXPECT_LT(elapsed, 1.0);

  // 规范清理 Channel 状态后再关闭 fd（验证 Channel 析构断言）
  timerChannel.disableAll();
  timerChannel.remove();
  ::close(timerfd);
}

// 3. 验证跨线程 runInLoop 与 eventfd 瞬间唤醒机制
TEST(ReactorTest, CrossThreadWakeup) {
  EventLoop loop;
  std::atomic<int> result{0};

  Thread worker(
      [&]() {
        // 故意先休眠 30ms，确保主线程的 loop() 已经进入 epoll_wait 深度睡眠
        std::this_thread::sleep_for(std::chrono::milliseconds(30));

        // 跨线程投递任务，通过 eventfd 按门铃唤醒主线程
        loop.runInLoop([&]() {
          EXPECT_TRUE(loop.isInLoopThread());
          result = 42;
          loop.quit();
        });
      },
      "WakeupSender");

  Timestamp start = Timestamp::now();
  worker.start();
  loop.loop();
  double elapsed = ysnet::base::timeDifference(Timestamp::now(), start);

  worker.join();
  EXPECT_EQ(result.load(), 42);
  // 验证确实是瞬间唤醒，绝没有阻塞满 10 秒
  EXPECT_LT(elapsed, 1.0);
}

// 4. 【核心边界】：验证在 doPendingFunctors 执行过程中再次 queueInLoop
// 的自唤醒机制
TEST(ReactorTest, RequeueInsidePendingFunctor) {
  EventLoop loop;
  std::atomic<bool> task1Done{false};
  std::atomic<bool> task2Done{false};

  Thread worker(
      [&]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        loop.runInLoop([&]() {
          task1Done = true;
          // 此时正处于 callingPendingFunctors_ == true 的上下文中！
          // 再次调用 queueInLoop，必须触发 wakeup()，否则下一轮 epoll_wait
          // 会睡死 10 秒！
          loop.queueInLoop([&]() {
            task2Done = true;
            loop.quit();
          });
        });
      },
      "RequeueSender");

  Timestamp start = Timestamp::now();
  worker.start();
  loop.loop();
  double elapsed = ysnet::base::timeDifference(Timestamp::now(), start);

  worker.join();
  EXPECT_TRUE(task1Done.load());
  EXPECT_TRUE(task2Done.load());
  EXPECT_LT(elapsed, 1.0);
}

// 5. 【生命守卫验证】：测试 Channel::tie_ 防止宿主对象在回调中途析构崩溃
TEST(ReactorTest, ChannelTieLifecycleGuard) {
  EventLoop loop;

  struct DummyOwner {
    explicit DummyOwner(bool &destroyedFlag) : destroyed(destroyedFlag) {}
    ~DummyOwner() { destroyed = true; }
    bool &destroyed;
  };

  // 场景 A：回调执行期间外部抹掉 shared_ptr，guard 必须保住对象直到回调彻底结束
  {
    bool isDestroyed = false;
    auto owner = std::make_shared<DummyOwner>(isDestroyed);
    Channel ch(&loop, -1); // 仅测试 handleEvent，不加入 Poller
    ch.tie(owner);
    ch.set_revents(0x001); // 模拟 EPOLLIN 就绪

    bool destroyedInsideCallback = true;
    ch.setReadCallback([&](Timestamp) {
      owner.reset();                         // 回调中途抹除外部强引用！
      destroyedInsideCallback = isDestroyed; // 此时必须依然存活（false）
    });

    ch.handleEvent(Timestamp::now());

    // 回调内部期间，因为 tie_.lock() 持有了 guard，对象绝对活着
    EXPECT_FALSE(destroyedInsideCallback);
    // handleEvent 返回、guard 离开作用域后，对象才真正析构
    EXPECT_TRUE(isDestroyed);
  }

  // 场景 B：宿主在事件到来前已经死亡，tie_ 必须拦截回调防止悬空访问
  {
    bool isDestroyed = false;
    auto owner = std::make_shared<DummyOwner>(isDestroyed);
    Channel ch(&loop, -1);
    ch.tie(owner);
    ch.set_revents(0x001);

    bool callbackInvoked = false;
    ch.setReadCallback([&](Timestamp) { callbackInvoked = true; });

    owner.reset(); // 提前销毁宿主
    EXPECT_TRUE(isDestroyed);

    ch.handleEvent(Timestamp::now());
    // 宿主已死，回调绝不能被触发
    EXPECT_FALSE(callbackInvoked);
  }
}