#include "common/lockfree_queue.h"

#include <gtest/gtest.h>
#include <thread>

namespace mdp {
namespace test {

TEST(LockFreeQueueTest, PushAndPop) {
  LockFreeQueue<int, 16> queue;
  EXPECT_TRUE(queue.push(42));

  auto value = queue.pop();
  ASSERT_TRUE(value.has_value());
  EXPECT_EQ(*value, 42);
}

TEST(LockFreeQueueTest, EmptyQueue) {
  LockFreeQueue<int, 16> queue;

  auto value = queue.pop();
  EXPECT_FALSE(value.has_value());
}

TEST(LockFreeQueueTest, FullQueue) {
  LockFreeQueue<int, 4> queue;

  EXPECT_TRUE(queue.push(1));
  EXPECT_TRUE(queue.push(2));
  EXPECT_TRUE(queue.push(3));
  EXPECT_FALSE(queue.push(4)); // 隊列滿（capacity - 1）
}

TEST(LockFreeQueueTest, FIFO) {
  LockFreeQueue<int, 16> queue;

  queue.push(1);
  queue.push(2);
  queue.push(3);

  EXPECT_EQ(*queue.pop(), 1);
  EXPECT_EQ(*queue.pop(), 2);
  EXPECT_EQ(*queue.pop(), 3);
}

TEST(LockFreeQueueTest, ProducerConsumer) {
  LockFreeQueue<int, 1024> queue;

  const int num_items = 1000;
  std::thread producer([&queue]() {
    for (int i = 0; i < num_items; ++i) {
      while (!queue.push(i)) {
        std::this_thread::yield();
      }
    }
  });

  int received = 0;
  std::thread consumer([&queue, &received]() {
    for (int i = 0; i < num_items; ++i) {
      while (true) {
        auto value = queue.pop();
        if (value) {
          EXPECT_EQ(*value, i);
          ++received;
          break;
        }
        std::this_thread::yield();
      }
    }
  });

  producer.join();
  consumer.join();

  EXPECT_EQ(received, num_items);
}

} // namespace test
} // namespace mdp
