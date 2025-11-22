#include "processing/order_book.h"
#include <optional>
#include <vector>

namespace mdp {

void OrderBook::add_order(uint64_t order_id, uint32_t price, uint32_t quantity,
                          char side) {
  orders_[order_id] = Order{order_id, price, quantity, side};

  if (side == 'B') {
    auto &level = bids_[price];
    level.price = price;
    level.quantity += quantity;
    ++level.order_count;
  } else {
    auto &level = asks_[price];
    level.price = price;
    level.quantity += quantity;
    ++level.order_count;
  }
}

void OrderBook::delete_order(uint64_t order_id) {
  auto it = orders_.find(order_id);
  if (it == orders_.end()) {
    return;
  }

  const Order &order = it->second;

  if (order.side == 'B') {
    auto level_it = bids_.find(order.price);
    level_it->second.quantity -= order.quantity;
    --(level_it->second.order_count);

    if (level_it->second.order_count == 0) {
      bids_.erase(level_it);
    }

  } else {
    auto level_it = asks_.find(order.price);
    level_it->second.quantity -= order.quantity;
    --(level_it->second.order_count);

    if (level_it->second.order_count == 0) {
      asks_.erase(level_it);
    }
  }

  orders_.erase(it);
}

void OrderBook::modify_order(uint64_t order_id, uint32_t new_quantity) {
  auto it = orders_.find(order_id);
  if (it == orders_.end()) {
    return;
  }

  Order &order = it->second;
  int32_t qty_diff =
      static_cast<int32_t>(new_quantity) - static_cast<int32_t>(order.quantity);

  if (order.side == 'B') {
    auto level_it = bids_.find(order.price);
    if (level_it != bids_.end()) {
      level_it->second.quantity += qty_diff;
    }
  } else {
    auto level_it = asks_.find(order.price);
    if (level_it != asks_.end()) {
      level_it->second.quantity += qty_diff;
    }
  }

  order.quantity = new_quantity;
}

std::optional<uint32_t> OrderBook::get_best_bid() const {
  if (bids_.empty()) {
    return std::nullopt;
  }

  return bids_.begin()->first;
}

std::optional<uint32_t> OrderBook::get_best_ask() const {
  if (asks_.empty()) {
    return std::nullopt;
  }

  return asks_.begin()->first;
}

std::vector<PriceLevel> OrderBook::get_bid_levels(size_t depth) const {
  std::vector<PriceLevel> levels;

  size_t count = 0;
  for (const auto &[price, level] : bids_) {
    if (count >= depth) {
      break;
    }
    levels.push_back(level);
    ++count;
  }

  return levels;
}

std::vector<PriceLevel> OrderBook::get_ask_levels(size_t depth) const {
  std::vector<PriceLevel> levels;
  size_t count = 0;
  for (const auto &[price, level] : asks_) {
    if (count >= depth) {
      break;
    }
    levels.push_back(level);
    ++count;
  }

  return levels;
}

} // namespace mdp
