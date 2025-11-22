#include <common/lockfree_queue.h>
#include <network/udp_multicast_receiver.h>
#include <spdlog/common.h>
#include <spdlog/spdlog.h>

int main() {
  spdlog::set_level(spdlog::level::info);
  spdlog::info("Starting UDP Multicast Receiver...");

  try {
    // 建立接收器
    mdp::UdpMulticastReceiver receiver("239.255.0.1", 12345);

    // 設定較大的接收緩衝區（減少丟包）
    receiver.set_receive_buffer_size(8 * 1024 * 1024); // 8MB

    spdlog::info("Listening on 239.255.0.1:12345...");

    // 接收資料
    std::vector<char> buffer(65536);

    while (true) {
      ssize_t bytes = receiver.receive(buffer.data(), buffer.size());

      if (bytes > 0) {
        spdlog::info("Received {} bytes", bytes);
      } else if (bytes < 0) {
        spdlog::error("Receive error");
        break;
      }
    }

  } catch (const std::exception &e) {
    spdlog::error("Error: {}", e.what());
    return 1;
  }

  return 0;
}
