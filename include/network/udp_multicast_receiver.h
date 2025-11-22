#pragma once
#include <cstdint>
#include <string>

namespace mdp {

class UdpMulticastReceiver {
public:
  UdpMulticastReceiver(const std::string &multicast_ip, uint16_t port,
                       const std::string &interface_ip = "0.0.0.0");

  ~UdpMulticastReceiver();

  // UDP 每次 recv() 返回的 bytes 就是一個完整封包的大小（22 bytes）
  ssize_t receive(char *buffer, size_t buffer_size);

  /// 設定 socket 分配的接收緩衝區大小，在高頻、突發數據流中，預設的
  /// 大小事不夠裝的，會導致封包丟棄 (Udp 不會重傳)
  void set_receive_buffer_size(int size);

  void set_receive_timeout(int seconds);

private:
  int socket_fd_;
  void join_multicast_group(const std::string &multicast_ip,
                            const std::string &interface_ip);
};
} // namespace mdp
