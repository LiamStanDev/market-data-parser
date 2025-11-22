#include "network/udp_multicast_receiver.h"

#include <arpa/inet.h>
#include <asm-generic/socket.h>
#include <bits/types/struct_timeval.h>
#include <netinet/in.h>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>

namespace mdp {

UdpMulticastReceiver::UdpMulticastReceiver(const std::string &multicast_ip,
                                           uint16_t port,
                                           const std::string &interface_ip) {

  socket_fd_ = ::socket(AF_INET, SOCK_DGRAM, 0);
  if (socket_fd_ < 0) {
    throw std::runtime_error("Fail to create socket");
  }

  int reuse = 1;
  if (::setsockopt(socket_fd_, SOL_SOCKET, SO_REUSEADDR, &reuse,
                   sizeof(reuse))) {
    ::close(socket_fd_);
    throw std::runtime_error("Fail to set SO_REUSEADDR");
  }

  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_ANY);
  addr.sin_port = htons(port);

  if (::bind(socket_fd_, reinterpret_cast<sockaddr *>(&addr),
             sizeof(sockaddr_in))) {
    close(socket_fd_);
    throw std::runtime_error("Failed to bind socket");
  }
  join_multicast_group(multicast_ip, interface_ip);
}

UdpMulticastReceiver::~UdpMulticastReceiver() {
  if (socket_fd_ >= 0) {
    ::close(socket_fd_);
  }
}

void UdpMulticastReceiver::join_multicast_group(
    const std::string &multicast_ip, const std::string &interface_ip) {
  ip_mreq mreq{};

  if (::inet_pton(AF_INET, multicast_ip.c_str(), &mreq.imr_multiaddr) != 1) {
    ::close(socket_fd_);
    throw std::runtime_error("Invalid multicast IP address");
  }

  if (::inet_pton(AF_INET, interface_ip.c_str(), &mreq.imr_interface) != 1) {
    ::close(socket_fd_);
    throw std::runtime_error("Invalid interface IP address");
  }

  if (::setsockopt(socket_fd_, IPPROTO_IP, IP_ADD_MEMBERSHIP, &mreq,
                   sizeof(mreq)) < 0) {
    close(socket_fd_);
    throw std::runtime_error("Failed to join multicast group");
  }
}

ssize_t UdpMulticastReceiver::receive(char *buffer, size_t buffer_size) {
  // recv() 比 read() 多了一個 flags，特別用於接收 socket, 0 表示與 read 相同
  return ::recv(socket_fd_, buffer, buffer_size, 0);
}

void UdpMulticastReceiver::set_receive_buffer_size(int size) {
  if (::setsockopt(socket_fd_, SOL_SOCKET, SO_RCVBUF, &size, sizeof(size))) {
    throw std::runtime_error("Failed to reset recieve buffer size");
  }
}

void UdpMulticastReceiver::set_receive_timeout(int seconds) {
  timeval tv{};
  tv.tv_sec = seconds;
  if (::setsockopt(socket_fd_, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv))) {
    throw std::runtime_error("Failed to set receive timeout");
  }
}

} // namespace mdp
