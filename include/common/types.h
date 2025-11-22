#pragma once

#include <cstdint>

namespace mdp {

enum class MessageType : uint8_t {
  ADD_ORDER = 'A',
  DELETE_ORDER = 'D',
  MODIFY_ORDER = 'M',
  TRADE = 'T'
};

#pragma pack(push, 1)
struct OrderMessage {
  MessageType type;
  uint64_t order_id;
  uint32_t symbol_id;
  uint32_t price; // price * 10000
  uint32_t quantity;
  char side; // 'B' = "Buy", 'S' = Sell
};

#pragma pack(pop)

struct PriceLevel {
  uint32_t price;
  uint32_t quantity;
  uint32_t order_count;
};

} // namespace mdp
