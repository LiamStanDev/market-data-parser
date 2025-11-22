#pragma once

#include "common/types.h"

#include <cstdint>
#include <map>
#include <optional>
#include <unordered_map>
#include <vector>

namespace mdp {

struct Order {
  uint64_t order_id;
  uint32_t price; // price * 10000
  uint32_t quantity;
  char side;
};

class OrderBook {
public:
  void add_order(uint64_t order_id, uint32_t price, uint32_t quantity,
                 char side);
  void delete_order(uint64_t order_id);
  void modify_order(uint64_t order_id, uint32_t new_quantity);

  std::optional<uint32_t> get_best_bid() const;
  std::optional<uint32_t> get_best_ask() const;

  std::vector<PriceLevel> get_bid_levels(size_t depth) const;
  std::vector<PriceLevel> get_ask_levels(size_t depth) const;

private:
  std::unordered_map<uint64_t, Order> orders_;
  std::map<uint32_t, PriceLevel, std::greater<>> bids_; // 降序
  std::map<uint32_t, PriceLevel> asks_;                 // 升序
};

} // namespace mdp
