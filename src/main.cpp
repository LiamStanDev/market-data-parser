#include "common/lockfree_queue.h"
#include "common/types.h"
#include "network/udp_multicast_receiver.h"
#include "parser/message_parser.h"
#include "processing/metric_calculator.h"
#include "processing/order_book.h"

#include <cerrno>
#include <csignal>
#include <exception>
#include <spdlog/common.h>
#include <spdlog/spdlog.h>

#include <atomic>
#include <thread>
#include <unordered_map>
#include <vector>

std::atomic<bool> g_running{true};

void signal_handler(int signal) {
  spdlog::info("Received signal {}, shutting down...", signal);
  g_running.store(false, std::memory_order_relaxed);
}

int main() {
  std::signal(SIGINT, signal_handler);  // handle Ctrl+C
  std::signal(SIGTERM, signal_handler); // handle kill

  spdlog::set_level(spdlog::level::debug);
  spdlog::info("Starting Market Data Parser...");

  mdp::LockFreeQueue<std::vector<char>, 65536> packet_queue;

  // 創建組件
  mdp::MessageParser parser;
  // symbol -> orderbook
  std::unordered_map<uint32_t, mdp::OrderBook> order_books;
  mdp::MetricCalculator calculator;

  // 統計數據
  std::atomic<uint64_t> packets_received{0};
  std::atomic<uint64_t> packets_processed{0};
  std::atomic<uint64_t> packets_dropped{0};

  // 接收數據
  std::thread producer([&]() {
    try {
      mdp::UdpMulticastReceiver data_receiver("239.255.0.1", 12345);
      data_receiver.set_receive_buffer_size(8 * 1024 * 1024); // 8MB
      data_receiver.set_receive_timeout(1);

      spdlog::info("Producer thread started, listening on 239.255.0.1:12345");

      std::vector<char> buffer(65536);

      while (g_running.load(std::memory_order_relaxed)) {
        ssize_t bytes = data_receiver.receive(buffer.data(), buffer.size());

        if (bytes > 0) {
          packets_received.fetch_add(1, std::memory_order_relaxed);

          std::vector<char> packet(buffer.begin(), buffer.begin() + bytes);

          if (!packet_queue.push(std::move(packet))) {
            packets_dropped.fetch_add(1, std::memory_order_relaxed);
            spdlog::warn("Queue full, dropping packet");
          }
        } else if (bytes < 0) {
          // 超時
          if (errno == EAGAIN || errno == EWOULDBLOCK) {
            continue;
          }
          spdlog::error("Receive error");
          break;
        }
      }

    } catch (const std::exception &e) {
      spdlog::error("Producer error: {}", e.what());
    }

    spdlog::info("Producer thread stopped");
  });

  std::thread consumer([&]() {
    spdlog::info("Consumer thread started");

    while (g_running.load(std::memory_order_relaxed)) {
      auto packet = packet_queue.pop();

      if (!packet) {
        std::this_thread::yield();
        continue;
      }

      packets_processed.fetch_add(1, std::memory_order_relaxed);

      auto msg = parser.parse(packet->data(), packet->size());
      if (!msg) {
        continue;
      }

      auto &book = order_books[msg->symbol_id];

      switch (msg->type) {
      case mdp::MessageType::ADD_ORDER:
        book.add_order(msg->order_id, msg->price, msg->quantity, msg->side);
        break;
      case mdp::MessageType::DELETE_ORDER:
        book.delete_order(msg->order_id);
        break;

      case mdp::MessageType::MODIFY_ORDER:
        book.modify_order(msg->order_id, msg->quantity);
        break;

      case mdp::MessageType::TRADE:
        calculator.on_trade(msg->symbol_id, msg->price, msg->quantity);
        break;
      }

      if (auto spread = calculator.calculate_spread(book)) {
        spdlog::info("Symbol {}: Spread = {}", msg->symbol_id, *spread);
      }
    }
    spdlog::info("Consumer thread stopped");
  });

  // 統計輸出線程
  std::thread stats([&]() {
    while (g_running.load(std::memory_order_relaxed)) {
      std::this_thread::sleep_for(std::chrono::seconds(5));

      if (g_running.load(std::memory_order_relaxed)) {
        spdlog::info("Stats - Received: {}, Processed: {}, Dropped: {}",
                     packets_received.load(std::memory_order_relaxed),
                     packets_processed.load(std::memory_order_relaxed),
                     packets_dropped.load(std::memory_order_relaxed));
      }
    }
  });

  producer.join();
  consumer.join();
  stats.join();

  spdlog::info("Final Stats - Received: {}, Processed: {}, Dropped: {}",
               packets_received.load(), packets_processed.load(),
               packets_dropped.load());

  for (const auto &[symbol_id, book] : order_books) {
    double vwap = calculator.calculate_vwap(symbol_id);
    if (vwap > 0) {
      spdlog::info("Symbol {}: VWAP = {:.2f}", symbol_id, vwap);
    }
  }

  spdlog::info("Market Data Parser stopped");
  return 0;
}
